#!/usr/bin/env python3
"""Measure startup amortization for distinct, preprocessed C inputs."""
import argparse
from pathlib import Path
import statistics
import subprocess
import time

from bootstrap import HERE


SEPARATOR = b";; next translation unit"


def evaluate(sxml, sources):
    return subprocess.check_output(
        [sxml, "xquery", "--method=text", f"--param=sources={sources}", "batch.xq"], cwd=HERE
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sxml", required=True, type=Path)
    parser.add_argument("--work", required=True, type=Path)
    args = parser.parse_args()
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    sxml = args.sxml.resolve()
    manifests = []
    sources = []
    for index in range(12):
        source = work / f"version-{index}.i"
        source.write_text(
            ' const char *sxml_version_text(void);\n'
            'const char *sxml_version_text(void) {\n'
            f'    return "0" "." "4" "." "{index}";\n'
            '}\n'
        )
        manifest = source.with_suffix(".list")
        manifest.write_text(f"{source}\n")
        manifests.append(manifest)
        sources.append(source)
    batch_manifest = work / "all.list"
    batch_manifest.write_text("".join(f"{source}\n" for source in sources))

    separate = []
    batch = []
    for _ in range(3):
        start = time.perf_counter()
        expected = [evaluate(sxml, manifest).rstrip(b"\n") for manifest in manifests]
        separate.append(time.perf_counter() - start)
        start = time.perf_counter()
        emitted = evaluate(sxml, batch_manifest)
        batch.append(time.perf_counter() - start)
        actual = [module.rstrip(b"\n") for module in emitted.split(SEPARATOR)]
        if actual != expected or len(set(actual)) != len(sources):
            raise ValueError("Batch must emit the same distinct LLVM modules as separate runs")
    print(f"Separate processes: {statistics.median(separate):.3f} s")
    print(f"One process: {statistics.median(batch):.3f} s")


if __name__ == "__main__":
    main()
