#!/usr/bin/env python3
"""CMake compiler launcher for the verified C bootstrap translation units."""

import os
from pathlib import Path
import subprocess
import sys

from bootstrap import HERE, REPO, compile_object


def main():
    command = sys.argv[1:]
    units = (HERE / "units.txt").read_text().splitlines()
    if "-c" not in command:
        subprocess.run(command, check=True)
        return
    source = Path(command[command.index("-c") + 1]).resolve()
    if not source.is_relative_to(REPO) or source.relative_to(REPO).as_posix() not in units:
        subprocess.run(command, check=True)
        return

    stage = Path(os.environ["SXML_BOOTSTRAP"]).resolve(strict=True)
    work = Path.cwd() / "bootstrap-ir" / source.relative_to(REPO).with_suffix("")
    work.mkdir(parents=True, exist_ok=True)
    output = Path(command[command.index("-o") + 1]).resolve()
    entry = {"arguments": command, "directory": Path.cwd()}
    compile_object(entry, stage, work, source, output)
    print(f"SXML bootstrap: {source.relative_to(REPO)}", flush=True)


if __name__ == "__main__":
    main()
