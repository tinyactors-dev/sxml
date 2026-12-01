#!/usr/bin/env python3
"""Build a C object through SXML and optionally relink targets with it."""

import argparse
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
REPO = Path(os.environ.get("SXML_BOOTSTRAP_REPOSITORY", HERE.parent.parent)).resolve()


def unit_name(source, build):
    if source.is_relative_to(build / "generated"):
        return source.relative_to(build)
    if source.is_relative_to(REPO):
        return source.relative_to(REPO)
    return None


def run(command, *, cwd=None, output=None):
    if output is None:
        subprocess.run(command, cwd=cwd, check=True)
    else:
        with output.open("wb") as stream:
            subprocess.run(command, cwd=cwd, stdout=stream, check=True)


def compiler_entry(build, source):
    database = json.loads((build / "compile_commands.json").read_text())
    matches = [entry for entry in database if Path(entry["file"]).resolve() == source]
    if len(matches) > 1:
        # Platform sources are also built directly into conformance test drivers.
        matches = [entry for entry in matches if Path(entry["output"]).parts[0] != "tests"]
    if len(matches) != 1:
        raise ValueError(f"Expected one compilation entry for {source}, found {len(matches)}")
    return matches[0]


def preprocess(entry, output, run_command=run):
    command = list(entry["arguments"]) if "arguments" in entry else shlex.split(entry["command"])
    output_index = command.index("-o")
    del command[output_index:output_index + 2]
    command.remove("-c")
    run_command([*command, "-O0", "-E", "-P"], cwd=entry["directory"], output=output)
    return command[0]


def compile_object(entry, sxml, work, source, output=None, *, fused=False, run_command=run):
    prefix = work / source.stem
    preprocessed = prefix.with_suffix(".i")
    syntax = prefix.with_suffix(".syntax.xml")
    lowered = prefix.with_suffix(".ir.xml")
    llvm = prefix.with_suffix(".ll")
    obj = output if output is not None else work / Path(entry["output"]).name
    clang = preprocess(entry, preprocessed, run_command)
    if fused:
        run_command([sxml, "xquery", "--method=text", f"--param=source={preprocessed}", "compile.xq"],
            cwd=HERE, output=llvm)
    else:
        run_command([sxml, "xquery", "--method=xml", f"--param=source={preprocessed}", "parse.xq"],
            cwd=HERE, output=syntax)
        run_command([sxml, "xquery", "--method=xml", f"--context-item={syntax}", "lower.xq"],
            cwd=HERE, output=lowered)
        run_command([sxml, "transform", "emit.xsl", lowered], cwd=HERE, output=llvm)
    run_command([clang, "-Wno-override-module", "-O0", "-fPIC", "-x", "ir", "-c", llvm, "-o", obj])
    return obj


def mixed_inputs(build, work, objects):
    replacements = {}
    archives = {}
    for original, compiled in objects:
        parts = original.parts
        cmake = parts.index("CMakeFiles")
        target = parts[cmake + 1].removesuffix(".dir")
        archive = Path(*parts[:cmake]) / f"lib{target}.a"
        if (build / archive).is_file():
            archives.setdefault(archive, []).append(compiled)
        else:
            replacements[str(original)] = str(compiled)
    for relative, members in archives.items():
        archive = work / relative
        archive.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(build / relative, archive)
        run(["ar", "r", archive, *members])
        replacements[str(relative)] = str(archive)
    return replacements


def link(build, work, replacements, target):
    commands = subprocess.check_output(["ninja", "-t", "commands", target], cwd=build, text=True)
    command = shlex.split(commands.splitlines()[-1])
    if command[:2] != [":", "&&"] or command[-2:] != ["&&", ":"]:
        raise ValueError(f"Unexpected link command for {target}")
    command = [replacements.get(argument, argument) for argument in command[2:-2]]
    output = work / target
    output.parent.mkdir(parents=True, exist_ok=True)
    command[command.index("-o") + 1] = str(output)
    run(command, cwd=build)
    print(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=REPO / "build/release")
    parser.add_argument("--sxml", type=Path)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--fused", action="store_true", help="keep intermediate trees in memory")
    parser.add_argument("--link", action="append", default=[])
    parser.add_argument("sources", type=Path, nargs="+")
    args = parser.parse_args()
    build = args.build.resolve()
    sxml = args.sxml.resolve() if args.sxml else build / "apps/sxml"
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    objects = []
    for path in args.sources:
        base = build if path.parts[0] == "generated" else REPO
        source = (base / path).resolve()
        entry = compiler_entry(build, source)
        relative = unit_name(source, build)
        if relative is None:
            parser.error(f"Source is outside the repository and generated directory: {source}")
        unit_work = work if relative.parts[0] == "src" else work / "objects" / relative.parent
        unit_work.mkdir(parents=True, exist_ok=True)
        obj = compile_object(entry, sxml, unit_work, source, fused=args.fused)
        objects.append((Path(entry["output"]), obj))
        print(obj)
    if args.link:
        replacements = mixed_inputs(build, work, objects)
        for target in args.link:
            link(build, work, replacements, target)


if __name__ == "__main__":
    main()
