#!/usr/bin/env python3
"""Build a cold bootstrap host with the compiler's own XQuery syntax embedded."""
import argparse
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory

from bootstrap import HERE, REPO


QUERIES = ("compile.xq", "parse.xqm", "pipeline.xqm", "lower.xqm", "types.xqm")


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

    commands = subprocess.check_output(["ninja", "-t", "commands", "apps/sxml"], cwd=build, text=True)
    link = shlex.split(commands.splitlines()[-1])[2:-2]
    output_index = link.index("-o")
    libraries = []
    for option in link[output_index + 2:]:
        alternative = optimized / option if optimized else None
        libraries.append(alternative if alternative and alternative.is_file() else option)
    common = [link[0], "-std=c17", "-O2", "-I", REPO / "include", "-I", REPO / "src", "-Wall",
              "-Wextra", "-Werror"]

    with TemporaryDirectory(prefix="sxml-query-asts-") as directory:
        work = Path(directory)
        generator = work / "prepare-query-asts"
        subprocess.run([*common, HERE / "prepare-query-asts.c", "-o", generator, *libraries],
                       cwd=build, check=True)
        with (work / "prepared-query-asts.inc").open("wb") as stream:
            subprocess.run([generator, *(HERE / query for query in QUERIES)], stdout=stream, check=True)
        subprocess.run([*common, "-I", work, *link[1:output_index], HERE / "use-query-asts.c",
                        "-Wl,--wrap=sxml_xquery_build_ast", "-o", output, *libraries],
                       cwd=build, check=True)


if __name__ == "__main__":
    main()
