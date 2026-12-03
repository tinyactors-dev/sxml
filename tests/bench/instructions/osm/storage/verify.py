"""Compare retained XQuery answers with the SQLite reference outputs."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import time

parser = argparse.ArgumentParser()
parser.add_argument("bench", type=Path)
parser.add_argument("osm_directory", type=Path)
parser.add_argument("reference_results", type=Path)
parser.add_argument("runs", type=Path)
parser.add_argument("--scratch", type=Path)
parser.add_argument("--cpu", default="2")
parser.add_argument("--warmup", default="3")
parser.add_argument("--count", default="7")
parser.add_argument("--lookup-only", action="store_true")
args = parser.parse_args()
queries = Path(__file__).resolve().parent.parent
for name in ("monaco", "luxembourg"):
    target = args.runs / name
    target.mkdir(parents=True, exist_ok=True)
    reference = args.reference_results / name
    shutil.copyfile(reference / "ids.txt", target / "ids.txt")
    environment = os.environ.copy()
    if args.lookup_only:
        environment["SXML_BENCH_QUERY"] = "lookup"
    if args.scratch is not None:
        environment["SXML_BENCH_SCRATCH"] = str(args.scratch)
    with (target / "sxml.tsv").open("w") as timing, (target / "stderr.txt").open("w") as errors:
        with subprocess.Popen(["taskset", "-c", args.cpu, str(args.bench.resolve()),
            str(args.osm_directory / f"{name}.osm"), str(target), str(queries), args.warmup, args.count],
            stdout=timing, stderr=errors, env=environment) as process:
            maximum = {"RssAnon": 0, "RssFile": 0}
            while True:
                try:
                    status = Path(f"/proc/{process.pid}/status").read_text()
                    fields = dict(line.split(":", 1) for line in status.splitlines() if ":" in line)
                    for key in maximum:
                        maximum[key] = max(maximum[key], int(fields.get(key, "0").split()[0]))
                except FileNotFoundError:
                    pass
                pid, result, usage = os.wait4(process.pid, os.WNOHANG)
                if pid != 0:
                    process.returncode = os.waitstatus_to_exitcode(result)
                    assert process.returncode == 0, (name, process.returncode, target / "stderr.txt")
                    break
                time.sleep(0.1)
    maximum["peakRSS"] = usage.ru_maxrss
    (target / "memory.tsv").write_text("".join(f"{key}_KiB\t{value}\n" for key, value in maximum.items()))
    compared = set()
    for path in target.glob("*.sxml.txt"):
        expected = reference / path.name.replace(".sxml.", ".sqlite.")
        assert path.read_bytes() == expected.read_bytes(), path
        compared.add(path.name)
    assert len(compared) == (1 if args.lookup_only else 5), compared
    print(name, "verified", flush=True)
