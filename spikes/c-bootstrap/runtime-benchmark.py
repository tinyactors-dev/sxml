#!/usr/bin/env python3
"""Compare code generated for the same SXML sources with the native benchmark."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import shlex
import subprocess

from benchmark import native_command
from bootstrap import HERE, REPO, link as link_target, mixed_inputs, run, unit_name


WORKLOADS = ("graph", "xml", "xslt", "xsd")
VARIANTS = ("bootstrap_O0", "clang_O0", "clang_O3", "bootstrap_IR_O2", "bootstrap_IR_O3")
DRIVER = REPO / "tests/bench/instructions"


def compile_variant(entries, build, directory, variant, jobs):
    def compile_entry(entry):
        original = Path(entry["output"])
        output = directory / "objects" / original
        output.parent.mkdir(parents=True, exist_ok=True)
        if variant.startswith("bootstrap_IR_"):
            llvm = build / "bootstrap-ir" / original.with_suffix("") / (Path(entry["file"]).stem + ".ll")
            compiler = shlex.split(entry["command"])[0]
            command = [compiler, "-Wno-override-module", f"-O{variant[-1]}", "-fPIC", "-x", "ir",
                       "-c", llvm, "-o", output]
        else:
            command = native_command(entry, output, int(variant[-1]))
        run(command, cwd=entry["directory"])
        return original, output

    if variant == "bootstrap_O0":
        return {}
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        return mixed_inputs(build, directory, list(pool.map(compile_entry, entries)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", required=True, type=Path, help="Complete strict bootstrap CMake build")
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--valgrind", default="valgrind")
    parser.add_argument("--valgrind-include", type=Path, default=Path("/usr/include"))
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--variant", choices=VARIANTS, action="append")
    parser.add_argument("--link-cli", action="store_true", help="Also relink the SXML CLI with each variant")
    args = parser.parse_args()
    build = args.build.resolve()
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    units = {unit for unit in (HERE / "units.txt").read_text().splitlines() if not unit.startswith("apps/")}
    entries = {}
    for entry in json.loads((build / "compile_commands.json").read_text()):
        name = unit_name(Path(entry["file"]), build)
        if name and name.as_posix() in units:
            entries[name.as_posix()] = entry
    if entries.keys() != units:
        parser.error(f"Build is missing compilation entries for {', '.join(sorted(units - entries.keys()))}")

    commands = subprocess.check_output(["ninja", "-t", "commands", "tests/host_shim_test"], cwd=build, text=True)
    link = shlex.split(commands.splitlines()[-1])[2:-2]
    first_library = link.index("-o") + 2
    driver = []
    for name in ("instruction_bench", "graph_control", "xml_control"):
        output = work / f"{name}.o"
        run([link[0], "-O3", "-std=c17", "-I", REPO / "include", "-I", REPO / "src", "-I",
             REPO / "bindings/host", "-I", REPO / "third_party/mpdecimal/libmpdec",
             "-I", args.valgrind_include, "-c", DRIVER / f"{name}.c", "-o", output])
        driver.append(output)

    for variant in args.variant or VARIANTS:
        directory = work / variant
        directory.mkdir(exist_ok=True)
        libraries = compile_variant(entries.values(), build, directory, variant, args.jobs)
        if args.link_cli:
            link_target(build, directory, libraries, "apps/sxml")
        executable = directory / "bench"
        run([link[0], *driver, "-o", executable,
             *(libraries.get(flag, flag) for flag in link[first_library:])], cwd=build)
        for workload in WORKLOADS:
            profile = directory / f"{workload}.callgrind"
            run([args.valgrind, "--tool=callgrind", "--collect-atstart=no", "--quiet",
                 f"--callgrind-out-file={profile}", executable, workload])
            instructions, = [int(line.split()[1]) for line in profile.read_text().splitlines()
                             if line.startswith("summary:")]
            print(f"{variant} {workload} {instructions}", flush=True)


if __name__ == "__main__":
    main()
