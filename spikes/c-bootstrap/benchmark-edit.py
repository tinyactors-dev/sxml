#!/usr/bin/env python3
"""Measure a verified edit from a changed C file to a relinked test program."""
import argparse
from contextlib import contextmanager, nullcontext
import json
from pathlib import Path
import re
import shlex
import statistics
import subprocess
import time

from benchmark import native_command
from bootstrap import HERE, REPO, compiler_entry, preprocess
from llvm_backend import Backend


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

C_PUNCTUATION = re.compile(rb''' "(?:[^"\\]|\\.)*" | '(?:[^'\\]|\\.)*' | [{};] ''', re.X)


def fragment_bounds(source, function):
    """Find a candidate definition in preprocessed C; iXML verifies it later."""
    head = re.compile(rb"^[^{};\n]*\b" + function.encode() + rb"\s*\(", re.M)
    for match in head.finditer(source):
        depth = 0
        for token in C_PUNCTUATION.finditer(source, match.end()):
            if token[0] == b"{" and depth == 0:
                opening = token.start()
                depth = 1
            elif token[0] == b"{":
                depth += 1
            elif token[0] == b"}":
                depth -= 1
                if depth == 0:
                    return match.start(), opening, token.end()
            elif token[0] == b";" and depth == 0:
                break
    raise ValueError(f"No candidate definition for {function}")


def edited_fragment(original, edited, bounds, function):
    start, opening, end = bounds
    suffix = original[end:]
    if not edited.startswith(original[:opening]) or not edited.endswith(suffix):
        raise ValueError("An edit outside the original function requires a full compile")
    fragment = edited[start:len(edited) - len(suffix)]
    # Confirm that the fixed declaration and suffix bound exactly one body.
    if fragment_bounds(fragment, function) != (0, opening - start, len(fragment)):
        raise ValueError("The replacement is not one complete function")
    return fragment


def command(entry):
    return shlex.split(entry["command"])


def measure(operation):
    begin = time.perf_counter()
    result = operation()
    return result, time.perf_counter() - begin


LLVM_FUNCTION = re.compile(rb"^define [^\n]*? @([-\w.$]+)\([^\n]*\) \{\n.*?^\}\n", re.M | re.S)
LLVM_SYMBOL = re.compile(rb"^(?:(declare|define) [^\n]*? )?@([-\w.$]+)[ (=]")


class EditableModule:
    def __init__(self, base, function):
        self.base = base
        self.name = function.encode()
        self.definition, = [match for match in LLVM_FUNCTION.finditer(base) if match[1] == self.name]
        self.symbols = {
            entry[2] for line in base.splitlines() if (entry := LLVM_SYMBOL.match(line))
        }

    def replace(self, fragment):
        replacement, = LLVM_FUNCTION.finditer(fragment)
        if replacement[1] != self.name or fragment[replacement.end():].strip():
            raise ValueError("LLVM edit has an unexpected definition")
        extra = []
        for line in fragment[:replacement.start()].splitlines(keepends=True):
            if not line.strip():
                continue
            entry = LLVM_SYMBOL.match(line)
            if entry is None:
                raise ValueError("Unexpected LLVM edit header")
            if entry[2] in self.symbols:
                if entry[1] == b"declare" or b" = external " in line:
                    continue
                raise ValueError("Edited function uses an existing private symbol")
            extra.append(line)
        return (self.base[:self.definition.start()] + b"".join(extra) +
                replacement[0] + self.base[self.definition.end():])


def receive(process):
    reply = process.stdout.readline()
    count = int(reply) if reply else 0
    result = process.stdout.read(count)
    if not count or len(result) != count:
        raise RuntimeError("The SXML worker failed to emit LLVM")
    return result


@contextmanager
def worker(path, source, function):
    if path is None:
        yield None
        return
    with subprocess.Popen([path, HERE.as_uri() + "/", source.as_uri(), function],
                          cwd=HERE, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as process:
        assert process.stdin is not None and process.stdout is not None
        try:
            yield process, EditableModule(receive(process), function)
        finally:
            process.stdin.close()
        if process.wait() != 0:
            raise RuntimeError("SXML worker exited unsuccessfully")


def compile_edit(session, backend, entry, original, bounds, function, work, output):
    process, module = session
    preprocessed = work / "edited.i"
    fragment = work / "fragment.i"
    _, preprocessing = measure(lambda: preprocess(entry, preprocessed))
    start = time.perf_counter()
    fragment.write_bytes(edited_fragment(original, preprocessed.read_bytes(), bounds, function))
    process.stdin.write(fragment.as_uri().encode() + b"\n")
    process.stdin.flush()
    llvm = module.replace(receive(process))
    frontend = time.perf_counter() - start
    _, codegen = measure(lambda: output.write_bytes(backend.emit(llvm)))
    return {"preprocess": preprocessing, "frontend": frontend, "backend": codegen}


def benchmark(build, work, name, samples, resident, backend):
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
    entry = {**entry, "arguments": [*flags, "-iquote", str(source.parent)]}
    initial = work / "initial.i"
    preprocess(entry, initial)
    original = initial.read_bytes()
    bounds = fragment_bounds(original, function)
    driver = work / "driver.c"
    driver.write_text(DRIVER)
    subprocess.run([clang, "-O2", "-I", REPO / "include", "-I", REPO / "src", "-c",
                    driver, "-o", work / "driver.o"], check=True)

    def relink(obj, exe):
        subprocess.run([clang, work / "driver.o", obj, build / "libsxml.a",
                        build / "grammars/libsxml_grammar_xpath.a",
                        build / "third_party/libsxml_tree_sitter.a", "-lm",
                        "-o", exe], check=True)

    results = {"clang": []}
    if resident is not None:
        results["sxml"] = []
    with worker(resident, initial, function) as process:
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
                        process, backend, entry, original, bounds, function, work, obj))
                _, linking = measure(lambda: relink(obj, exe))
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
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--worker", type=Path)
    parser.add_argument("--llvm", type=Path)
    parser.add_argument("--samples", type=int, default=15)
    args = parser.parse_args()
    if bool(args.worker) != bool(args.llvm) or args.samples < 1:
        parser.error("Provide both --worker and --llvm for the comparison, and a positive sample count")
    engine = Backend(args.llvm.resolve()) if args.llvm else nullcontext()
    with engine as backend:
        print(json.dumps({name: benchmark(args.build.resolve(), args.work.resolve() / name,
                                         name, args.samples, args.worker, backend)
                          for name in WORKLOADS}, indent=2))


if __name__ == "__main__":
    main()
