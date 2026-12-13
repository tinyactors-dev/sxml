#!/usr/bin/env python3
"""Fails when project code has a cycle in its call graph (D71: no C recursion).

clang-tidy's misc-no-recursion sees recursion within one file only. This gate
compiles every project file of src/, apps/ and the QT4 driver in
tests/qt4/driver/ (not third_party/, not the generated grammars/, not unit
tests) to LLVM bitcode with the flags of compile_commands.json, links each
program into one module (the library with the sxml CLI; the library with the
CLI framework, the stdio platform layer and the driver) and lists the
strongly connected components of its call graph
(`opt -passes=print-callgraph-sccs`), so it also finds recursion across
files. Calls through function pointers are not in the call graph:
review still checks those (D71).

Every test run runs it as the ctest lint/call-cycles (cmake/SxmlLint.cmake).
Usage: tools/check-call-cycles.py [BUILD-DIRECTORY]   (default build/debug)
Needs: python3, clang, llvm-link, llvm-nm and opt (the pinned conda:llvm-tools
in mise.toml).
"""
import concurrent.futures
import json
import os
import re
import shlex
import shutil
import subprocess
import sys

REPOSITORY_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PROJECT_DIRECTORIES = ("src", "apps", os.path.join("tests", "qt4", "driver"))
DRIVER_DIRECTORY = os.path.join("tests", "qt4", "driver")


def program_groups(sources):
    """The programs to link: each is checked as one module, so that the two
    main functions never meet (D71 review at the Phase 1 gate, D98)."""
    library = [source for source in sources if source.startswith("src" + os.sep)]
    cli = [source for source in sources if source.startswith("apps" + os.sep)]
    driver = [source for source in sources
              if source.startswith(DRIVER_DIRECTORY + os.sep)
              or source.startswith(os.path.join("apps", "cli_framework") + os.sep)
              or source == os.path.join("apps", "sxml", "platform_stdio.c")]
    return [("sxml", library + cli), ("sxml-qt4", library + driver)]


def find_tool(name):
    for candidate in (name + "-22", name):
        path = shutil.which(candidate)
        if path:
            return path
    sys.exit(f"check-call-cycles: {name} not found (the pinned conda:llvm-tools in mise.toml)")


def is_project_file(path):
    relative = os.path.relpath(path, REPOSITORY_ROOT)
    if not relative.endswith(".c") or relative.endswith("_test.c"):
        return False
    return any(relative.startswith(directory + os.sep) for directory in PROJECT_DIRECTORIES)


def bitcode_command(entry, clang, output):
    arguments = entry.get("arguments") or shlex.split(entry["command"])
    command = [clang]
    skip_next = False
    for argument in arguments[1:]:
        if skip_next:
            skip_next = False
            continue
        if argument in ("-o", "-c"):
            skip_next = argument == "-o"
            continue
        if argument.startswith("-fsanitize") or argument == entry["file"]:
            continue
        command.append(argument)
    return command + ["-c", "-emit-llvm", "-O0", "-w", "-o", output, entry["file"]]


def compile_all(build_directory, clang):
    with open(os.path.join(build_directory, "compile_commands.json")) as handle:
        entries = json.load(handle)
    output_directory = os.path.join(build_directory, "call-cycles")
    os.makedirs(output_directory, exist_ok=True)
    jobs = {}
    for entry in entries:
        path = os.path.normpath(os.path.join(entry["directory"], entry["file"]))
        if not is_project_file(path) or path in jobs:
            continue
        relative = os.path.relpath(path, REPOSITORY_ROOT)
        output = os.path.join(output_directory, relative.replace(os.sep, "__") + ".bc")
        jobs[path] = (entry, output)

    def run(job):
        entry, output = job
        result = subprocess.run(
            bitcode_command(entry, clang, output),
            cwd=entry["directory"], capture_output=True, text=True)
        if result.returncode != 0:
            sys.exit(f"check-call-cycles: cannot compile {entry['file']}:\n{result.stderr}")
        return output

    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 4) as pool:
        outputs = list(pool.map(run, jobs.values()))
    return {output: os.path.relpath(path, REPOSITORY_ROOT)
            for path, (_, output) in jobs.items()}, output_directory


def plain_name(name):
    # llvm-link renames colliding static functions to name.N.
    return re.sub(r"\.\d+$", "", name)


def defining_files(bitcode_files, llvm_nm):
    files_of = {}
    for bitcode, source in bitcode_files.items():
        result = subprocess.run([llvm_nm, "--defined-only", bitcode],
                                capture_output=True, text=True, check=True)
        for line in result.stdout.splitlines():
            fields = line.split()
            if len(fields) >= 2 and fields[-2] in ("T", "t"):
                files_of.setdefault(fields[-1], set()).add(source)
    return files_of


def find_cycles(bitcode_files, output_directory, program):
    llvm_link = find_tool("llvm-link")
    opt = find_tool("opt")
    linked = os.path.join(output_directory, program + ".bc")
    subprocess.run([llvm_link, "-o", linked, *sorted(bitcode_files)], check=True)
    result = subprocess.run(
        [opt, "-passes=print-callgraph-sccs", "-disable-output", linked],
        capture_output=True, text=True, check=True)
    cycles = []
    for line in (result.stdout + result.stderr).splitlines():
        match = re.match(r"SCC #\d+: (.*?)( \(Has self-loop\))?\.?$", line)
        if not match:
            continue
        names = [name.strip() for name in match.group(1).split(",")]
        if len(names) > 1 or match.group(2):
            cycles.append(sorted({plain_name(name) for name in names}))
    return cycles


def main():
    build_directory = os.path.abspath(
        sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPOSITORY_ROOT, "build", "debug"))
    clang = find_tool("clang")
    bitcode_files, output_directory = compile_all(build_directory, clang)
    sources = {source: bitcode for bitcode, source in bitcode_files.items()}
    cycles = []
    for program, group in program_groups(sorted(sources)):
        for cycle in find_cycles([sources[source] for source in group],
                                 output_directory, program):
            if cycle not in cycles:
                cycles.append(cycle)
    files_of = defining_files(bitcode_files, find_tool("llvm-nm"))

    for cycle in cycles:
        sources = sorted({source for name in cycle for source in files_of.get(name, ())})
        print(f"check-call-cycles: error: call cycle among these functions of {', '.join(sources)}: "
              f"{', '.join(cycle)}")
    if cycles:
        print("check-call-cycles: project code must not recurse (D71)")
        return 1
    print(f"check-call-cycles: {len(bitcode_files)} files, no call cycles")
    return 0


if __name__ == "__main__":
    sys.exit(main())
