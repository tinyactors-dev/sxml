#!/usr/bin/env python3
"""Measure serial source-to-object builds, including compiler startup."""
import argparse
import json
from pathlib import Path
import shlex
import statistics
import time

from bootstrap import REPO, compile_object, compiler_entry, run


STAGES = ("preprocess", "parse", "lower", "emit", "backend")


def native_command(entry, output, optimization):
    command = list(entry["arguments"]) if "arguments" in entry else shlex.split(entry["command"])
    command[command.index("-o") + 1] = str(output)
    return [*command, "-fPIC", f"-O{optimization}"]


def measure(entry, source, work, sxml, repeats, fused):
    samples = []
    for _ in range(repeats):
        sample = {}
        stages = iter(("preprocess", "frontend", "backend") if fused else STAGES)

        def timed(command, **kwargs):
            start = time.perf_counter()
            run(command, **kwargs)
            sample[next(stages)] = time.perf_counter() - start

        start = time.perf_counter()
        compile_object(entry, sxml, work, source, fused=fused, run_command=timed)
        sample["bootstrap"] = time.perf_counter() - start
        for optimization in (0, 3):
            start = time.perf_counter()
            run(native_command(entry, work / "native.o", optimization), cwd=entry["directory"])
            sample[f"clang_O{optimization}"] = time.perf_counter() - start
        samples.append(sample)
    return {
        "median_seconds": {key: statistics.median(sample[key] for sample in samples) for key in samples[0]},
        "samples": samples,
        "bytes": {
            extension: (work / f"{source.stem}.{extension}").stat().st_size
            for extension in (("i", "ll") if fused else ("i", "syntax.xml", "ir.xml", "ll"))
        },
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=REPO / "build/release")
    parser.add_argument("--sxml", type=Path)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--repeat", type=int, default=3)
    parser.add_argument("--fused", action="store_true", help="keep intermediate trees in memory")
    parser.add_argument("sources", nargs="+", type=Path)
    args = parser.parse_args()
    if args.repeat < 1:
        parser.error("--repeat must be positive")
    build = args.build.resolve()
    sxml = args.sxml.resolve() if args.sxml else build / "apps/sxml"
    results = {}
    for unit in args.sources:
        source = (build if unit.parts[0] == "generated" else REPO) / unit
        work = args.work.resolve() / unit
        work.mkdir(parents=True, exist_ok=True)
        results[str(unit)] = measure(
            compiler_entry(build, source.resolve()), source, work, sxml, args.repeat, args.fused)
    print(json.dumps(results, indent=2))


if __name__ == "__main__":
    main()
