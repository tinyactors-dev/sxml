#!/usr/bin/env python3
"""Link the resident C bootstrap worker against a built SXML host."""
import argparse
from pathlib import Path
import shlex
import subprocess

from bootstrap import HERE, REPO


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--optimized-archives", type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    build = args.build.resolve()
    optimized = args.optimized_archives.resolve() if args.optimized_archives else None
    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    commands = subprocess.check_output(["ninja", "-t", "commands", "tests/host_shim_test"], cwd=build, text=True)
    link = shlex.split(commands.splitlines()[-1])[2:-2]
    libraries = []
    for option in link[link.index("-o") + 2:]:
        alternative = optimized / option if optimized else None
        libraries.append(alternative if alternative and alternative.is_file() else option)
    subprocess.run([link[0], "-O2", "-std=c17", "-Wall", "-Wextra", "-Werror",
                    "-I", REPO / "include", "-I", REPO / "bindings/host",
                    HERE / "worker.c", "-o", output, *libraries], cwd=build, check=True)


if __name__ == "__main__":
    main()
