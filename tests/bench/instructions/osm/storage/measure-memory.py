"""Measure Linux process memory for one benchmark command."""
import argparse
import os
from pathlib import Path
import subprocess
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("output", type=Path)
parser.add_argument("command", nargs=argparse.REMAINDER)
args = parser.parse_args()
command = args.command
if command and command[0] == "--":
    command = command[1:]
if not command:
    parser.error("provide a benchmark command after the output directory")

args.output.mkdir(parents=True, exist_ok=True)
environment = dict(os.environ, OSM_BENCH_MEMORY="1")
maximum = {"RssAnon": 0, "RssFile": 0}
with (args.output / "timings.tsv").open("w") as timing, (args.output / "stderr.txt").open("w") as errors:
    with subprocess.Popen(command, env=environment, stdout=timing, stderr=errors) as process:
        status_path = Path(f"/proc/{process.pid}/status")
        while True:
            try:
                status = status_path.read_text()
                for line in status.splitlines():
                    key, _, value = line.partition(":")
                    if key in maximum:
                        maximum[key] = max(maximum[key], int(value.split()[0]))
            except (FileNotFoundError, ProcessLookupError):
                pass
            result = process.poll()
            if result is not None:
                if result:
                    raise SystemExit(f"Benchmark failed. See {args.output / 'stderr.txt'}")
                break
            time.sleep(0.005)

timings = (args.output / "timings.tsv").read_text().splitlines()
for line in timings:
    if line.startswith("memory\t"):
        _, phase, _, peak = line.split("\t")
        maximum[f"peakRSS_{phase}"] = int(peak)
if "peakRSS_exit" not in maximum:
    raise SystemExit("Benchmark did not report peak RSS")
summary = "".join(f"{key}_KiB\t{value}\n" for key, value in maximum.items())
(args.output / "memory.tsv").write_text(summary)
print(args.output, flush=True)
print(summary, end="", flush=True)
