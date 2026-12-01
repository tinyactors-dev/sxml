#!/usr/bin/env python3
"""Measure a verified edit from a changed C file to a relinked test program."""
import argparse
from contextlib import nullcontext
import json
from pathlib import Path
import shlex
import statistics
import subprocess
import time

from benchmark import native_command
from bootstrap import REPO, compiler_entry, preprocess
from llvm_backend import Backend
from warm import worker


WORKLOADS = {
    "memory": (
        "sxml_alignment_is_valid",
        "return alignment != 0 && (alignment & (alignment - 1)) == 0;",
        "return alignment != 0 && alignment <= {limit} && (alignment & (alignment - 1)) == 0;",
        lambda trial: 32 + trial * 31,
    ),
    "calendar": (
        "sxml_calendar_iso_weekday",
        "return ((day_number % 7) + 7 + 3) % 7 + 1;",
        "return ((day_number % 7) + 7 + ((day_number % {limit}) != 0)) % 7 + 1;",
        lambda trial: 2 + trial,
    ),
    "xpath_parse": (
        "sxml_xpath_parse",
        "if (text.byte_count > (size_t)UINT32_MAX - prefix.byte_count) {",
        ("if (text.byte_count > (size_t)UINT32_MAX - prefix.byte_count || "
         "text.byte_count > {limit}U) {{"),
        lambda trial: 8 + trial,
    ),
}

DRIVER = r"""
#include "sxml/memory.h"
#include "calendar_internal.h"
#include "xpath_ast_internal.h"
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    long limit = strtol(argv[2], NULL, 10);
    if (strcmp(argv[1], "memory") == 0) {
        for (size_t i = 0; i < 8192; ++i) {
            bool expected = false;
            for (size_t power = 1; power <= (size_t)limit; power *= 2) {
                expected |= i == power;
            }
            if (sxml_alignment_is_valid(i) != expected) return 1;
        }
    } else if (strcmp(argv[1], "calendar") == 0) {
        for (int64_t day = -1024; day <= 1024; ++day) {
            int64_t weekday = day;
            while (weekday < 0) weekday += 7;
            while (weekday >= 7) weekday -= 7;
            if (day % limit != 0 && ++weekday == 7) weekday = 0;
            if (sxml_calendar_iso_weekday(day) != weekday + 1) return 1;
        }
    } else {
        char expression[128];
        memset(expression, ' ', sizeof(expression));
        expression[0] = '1';
        for (size_t length = 1; length <= sizeof(expression); ++length) {
            const sxml_ast_build_request request = {
                .expression_text = {(const uint8_t *)expression, length},
                .allocator = sxml_default_allocator()
            };
            sxml_ast *ast = NULL;
            sxml_status status = sxml_xpath_build_ast(&request, &ast);
            sxml_ast_destroy(ast);
            if (status != (length > (size_t)limit ? SXML_STATUS_INVALID_ARGUMENT : SXML_STATUS_OK)) {
                return 1;
            }
        }
    }
    return 0;
}
"""

def command(entry):
    return shlex.split(entry["command"])


def measure(operation):
    begin = time.perf_counter()
    result = operation()
    return result, time.perf_counter() - begin


def compile_edit(session, backend, entry, work, output):
    preprocessed = work / "edited.i"
    _, preprocessing = measure(lambda: preprocess(entry, preprocessed))
    llvm, frontend = measure(lambda: session.replace(preprocessed, work / "fragment.i"))
    _, codegen = measure(lambda: output.write_bytes(backend.emit(llvm)))
    return {"preprocess": preprocessing, "frontend": frontend, "backend": codegen}


def benchmark(build, work, name, samples, resident, backend, whole_object):
    work.mkdir(parents=True, exist_ok=True)
    function, old, new, limit_for = WORKLOADS[name]
    source = REPO / f"src/{name}.c"
    original_source = source.read_text()
    if original_source.count(old) != 1:
        raise ValueError(f"{source.name} no longer matches the benchmark edit")
    entry = compiler_entry(build, source)
    clang = command(entry)[0]
    copy = work / source.name
    copy.write_text(original_source)
    flags = command(entry)
    flags[flags.index("-c") + 1] = str(copy)
    entry = {**entry, "arguments": [*flags, "-fPIC", "-iquote", str(source.parent)]}
    initial = work / "initial.i"
    preprocess(entry, initial)
    driver = work / "driver.c"
    driver.write_text(DRIVER)
    subprocess.run([clang, "-O2", "-I", REPO / "include", "-I", REPO / "src", "-c",
                    driver, "-o", work / "driver.o"], check=True)

    def relink(objects, exe):
        subprocess.run([clang, work / "driver.o", *objects, build / "libsxml.a",
                        build / "grammars/libsxml_grammar_xpath.a",
                        build / "third_party/libsxml_tree_sitter.a", "-lm",
                        "-o", exe], check=True)

    results = {"clang": []}
    if resident is not None:
        results["sxml"] = []
    start = time.perf_counter()
    with (worker(resident, initial, function, whole_object) if resident else nullcontext()) as session:
        cached = None
        if session is not None and not whole_object:
            cached = work / "unchanged.o"
            cached.write_bytes(backend.emit(session.unchanged()))
        setup = time.perf_counter() - start
        for index in range(samples):
            limit = limit_for(index)
            copy.write_text(original_source.replace(old, new.format(limit=limit)))
            for mode in (list(results) if index % 2 == 0 else list(reversed(results))):
                obj = work / f"{mode}.o"
                exe = work / f"{mode}.exe"
                if mode == "clang":
                    _, compilation = measure(lambda: subprocess.run(
                        native_command(entry, obj, 0), cwd=entry["directory"], check=True))
                    stages = {}
                else:
                    stages, compilation = measure(lambda: compile_edit(
                        session, backend, entry, work, obj))
                objects = [cached, obj] if cached is not None and mode == "sxml" else [obj]
                _, linking = measure(lambda: relink(objects, exe))
                _, execution = measure(lambda: subprocess.run([exe, name, str(limit)], check=True))
                results[mode].append({"compile": compilation, "link": linking, "run": execution,
                                      "total": compilation + linking + execution, **stages})
    summary = {mode: {stage: statistics.median(row[stage] for row in rows) for stage in rows[0]}
               for mode, rows in results.items()}
    if "sxml" in results:
        pairs = zip(results["clang"], results["sxml"], strict=True)
        differences = [clang_sample["total"] - sxml_sample["total"] for clang_sample, sxml_sample in pairs]
        summary["paired"] = {"median_seconds_saved": statistics.median(differences),
                             "sxml_wins": sum(difference > 0 for difference in differences),
                             "trials": len(differences)}
        summary["sxml_setup_seconds"] = setup
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--worker", type=Path)
    parser.add_argument("--llvm", type=Path)
    parser.add_argument("--samples", type=int, default=15)
    parser.add_argument("--whole-object", action="store_true", help="regenerate the whole edited object")
    args = parser.parse_args()
    if bool(args.worker) != bool(args.llvm) or not 1 <= args.samples <= 120:
        parser.error("Provide both --worker and --llvm for the comparison, and 1 to 120 samples")
    engine = Backend(args.llvm.resolve()) if args.llvm else nullcontext()
    with engine as backend:
        print(json.dumps({name: benchmark(args.build.resolve(), args.work.resolve() / name,
                                         name, args.samples, args.worker, backend, args.whole_object)
                          for name in WORKLOADS}, indent=2))


if __name__ == "__main__":
    main()
