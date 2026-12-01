#!/usr/bin/env python3
"""CMake compiler launcher for the verified C bootstrap translation units."""

import os
from pathlib import Path
import subprocess
import sys

from bootstrap import HERE, compile_object, unit_name


def main():
    command = sys.argv[1:]
    units = (HERE / "units.txt").read_text().splitlines()
    if "-c" not in command:
        subprocess.run(command, check=True)
        return
    source = Path(command[command.index("-c") + 1]).resolve()
    build = Path.cwd()
    unit = unit_name(source, build)
    if unit is None or unit.as_posix() not in units:
        if unit is not None and os.environ.get("SXML_BOOTSTRAP_REQUIRE_ALL") == "1" and unit.parts[0] in {
            "apps", "generated", "grammars", "src"
        }:
            raise SystemExit(f"SXML bootstrap: production source outside the manifest: {unit}")
        subprocess.run(command, check=True)
        return

    stage = Path(os.environ["SXML_BOOTSTRAP"]).resolve(strict=True)
    output = Path(command[command.index("-o") + 1]).resolve()
    # CLI and conformance drivers can compile one source with different flags.
    # Each object needs its own intermediate files when those jobs overlap.
    work = build / "bootstrap-ir" / output.relative_to(build).with_suffix("")
    work.mkdir(parents=True, exist_ok=True)
    entry = {"arguments": command, "directory": build}
    compile_object(entry, stage, work, source, output,
                   fused=os.environ.get("SXML_BOOTSTRAP_KEEP_TREES") != "1")
    print(f"SXML bootstrap: {unit}", flush=True)


if __name__ == "__main__":
    main()
