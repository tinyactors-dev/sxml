"""Compare one-query processes against existing indexed-page, SQLite and BaseX stores."""
import argparse
import ctypes
import json
import mmap
import os
from pathlib import Path
import re
from statistics import median
import subprocess
import threading
import time

SUITE = Path(__file__).resolve().parent
EXAMPLE = SUITE.parents[4] / "examples" / "indexed-pages"
LIBC = ctypes.CDLL(None, use_errno=True)
LIBC.mincore.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]


def resident_pages(path):
    size = path.stat().st_size
    if not size:
        return 0, 0
    count = (size + mmap.PAGESIZE - 1) // mmap.PAGESIZE
    with path.open("rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_COPY) as mapping:
        buffer = ctypes.c_char.from_buffer(mapping)
        vector = (ctypes.c_ubyte * count)()
        result = LIBC.mincore(ctypes.addressof(buffer), size, vector)
        del buffer
        if result != 0:
            raise OSError(ctypes.get_errno(), f"mincore {path}")
    return sum(value & 1 for value in vector), count


def evict(files):
    for path in files:
        with path.open("rb") as file:
            os.posix_fadvise(file.fileno(), 0, 0, os.POSIX_FADV_DONTNEED)
    counts = [resident_pages(path) for path in files]
    return tuple(map(sum, zip(*counts)))


def execute(command, cwd, out, stem, environment=None):
    peak = 0

    def sample(pid):
        nonlocal peak
        status = Path(f"/proc/{pid}/status")
        while not finished.is_set():
            try:
                for line in status.read_text().splitlines():
                    if line.startswith("VmHWM:"):
                        peak = max(peak, int(line.split()[1]))
                        break
            except (FileNotFoundError, ProcessLookupError):
                return
            finished.wait(0.001)

    finished = threading.Event()
    start = time.monotonic_ns()
    with (out / f"{stem}.stdout").open("w") as stdout, (out / f"{stem}.stderr").open("w") as stderr:
        with subprocess.Popen(command, cwd=cwd, stdout=stdout, stderr=stderr, env=environment) as child:
            monitor = threading.Thread(target=sample, args=(child.pid,))
            monitor.start()
            returncode = child.wait()
            elapsed = time.monotonic_ns() - start
            finished.set()
            monitor.join()
    if returncode:
        raise RuntimeError(f"{command[0]} exited {returncode}. See {out / (stem + '.stderr')}")
    lines = (out / f"{stem}.stdout").read_text().splitlines()
    if lines and lines[-1].startswith("memory\texit\t"):
        peak = int(lines.pop().split("\t")[-1])
    return "\n".join(lines).strip(), elapsed, peak


def reads(trace, root_files):
    files = {str(path) for path in root_files}
    count = 0
    opened = set()
    for line in trace.read_text().splitlines():
        capture = re.search(r"\b(?:read|readv|pread64|preadv|preadv2)\(\d+<([^>]+)>.*\)\s+= (\d+)", line)
        if capture and capture[1] in files and int(capture[2]):
            opened.add(capture[1])
            count += int(capture[2])
    return len(opened), count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sxml", type=Path, required=True)
    parser.add_argument("--sqlite", type=Path, required=True)
    parser.add_argument("--sqlite-db", type=Path, required=True)
    parser.add_argument("--basex-jar", type=Path)
    parser.add_argument("--basex-dbpath", type=Path)
    parser.add_argument("--xml", type=Path)
    parser.add_argument("--exi", type=Path)
    parser.add_argument("--projection", type=Path)
    parser.add_argument("--projection-native", type=Path)
    parser.add_argument("--hit", type=int, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cpu", default="4")
    parser.add_argument("--warm-runs", default=5, type=int)
    parser.add_argument("--cold-runs", default=3, type=int)
    parser.add_argument("--trace", action="store_true", help="trace store reads on hosts that allow strace")
    parser.add_argument("--sqlite-page-metrics", action="store_true",
                        help="record page-cache misses with a current sqlite-bench driver")
    args = parser.parse_args()
    if (args.basex_jar is None) != (args.basex_dbpath is None):
        parser.error("--basex-jar and --basex-dbpath must be supplied together")
    if args.projection_native is not None and args.projection is None:
        parser.error("--projection-native needs --projection")
    args.output.mkdir(parents=True, exist_ok=True)
    os.environ["OSM_BENCH_MEMORY"] = "1"
    pin = ["taskset", "-c", args.cpu]
    db = args.sqlite_db.resolve()
    roots = {"sqlite": [db]}
    base = None
    if args.basex_dbpath is not None:
        bx_path = args.basex_dbpath.resolve()
        base = ["java", f"-Dorg.basex.DBPATH={bx_path}", "-cp", str(args.basex_jar.resolve()), "org.basex.BaseX"]
        roots["basex"] = sorted(path for path in (bx_path / "osm").iterdir()
                                if path.is_file() and path.suffix == ".basex")
    for label, store in (("xml", args.xml), ("exi", args.exi)):
        if store is not None:
            store = store.resolve()
            roots[label] = [store / "index.xml", *sorted(store.glob("directory-*.xml")),
                            *sorted(store.glob(f"page-*.{label}"))]
    if args.projection is not None:
        roots["projection"] = sorted(args.projection.resolve().glob("*.bin"))
    if args.projection_native is not None:
        roots["projection-native"] = roots["projection"]
    rows = []
    summary = []
    access = []
    for shape, op, key in (("hit", "lookup", args.hit), ("miss", "lookup", -3), ("join", "join", 0)):
        native = [str(args.sqlite.resolve()), "once", str(db), op]
        if op == "lookup":
            native.append(str(key))
        sxml_commands = {label: [str(args.sxml.resolve()), "xquery",
                                f"--param=manifest={paths[0].as_uri()}", f"--param=operation={op}",
                                f"--param=id={key}", "--param=projection=coordinates", "query.xq"]
                         for label, paths in roots.items() if label in ("xml", "exi")}
        commands = {"sqlite": native}
        if base is not None:
            commands["basex"] = [*base, f"-boperation={op}", f"-bid={key}", str(SUITE / "basex-once.xq")]
        commands.update(sxml_commands)
        if args.projection is not None:
            commands["projection"] = [str(args.sxml.resolve()), "xquery", "--allow-file-access",
                                      f"--param=store={args.projection.resolve().as_uri()}",
                                      f"--param=operation={op}", f"--param=id={key}", "projection.xq"]
        if args.projection_native is not None:
            commands["projection-native"] = [str(args.projection_native.resolve()), op] + (
                [str(key)] if op == "lookup" else [])
        expected, _, _ = execute(pin + native, EXAMPLE, args.output, f"{shape}-expected")
        for backend, command in commands.items():
            directory = args.projection.resolve() if backend == "projection-native" else EXAMPLE
            warmup, _, _ = execute(pin + command, directory, args.output, f"{shape}-{backend}-prime")
            if warmup != expected:
                raise ValueError(f"{shape}: {backend} returned {warmup!r}, SQLite returned {expected!r}")
            for state, repeats in (("warm", args.warm_runs), ("evict", args.cold_runs)):
                times = []
                memory = []
                resident = []
                for index in range(repeats):
                    before, total = evict(roots[backend]) if state == "evict" else (None, None)
                    stem = f"{shape}-{backend}-{state}-{index}"
                    answer, ns, peak = execute(pin + command, directory, args.output, stem)
                    if answer != expected:
                        raise ValueError(f"Different result in {stem}")
                    rows.append((shape, backend, state, index, ns, peak, before, total))
                    times.append(ns)
                    memory.append(peak)
                    if before is not None:
                        resident.append(before)
                summary.append((shape, backend, state, int(median(times)), min(times), max(times),
                                max(memory), max(resident) if resident else None, total))
            opened = requested = None
            if args.trace:
                trace = args.output.resolve() / f"{shape}-{backend}.strace"
                trace_command = ["strace", "-f", "-yy", "-qq", "-e", "trace=read,readv,pread64,preadv,preadv2",
                                 "-o", str(trace)]
                answer, _, _ = execute([*pin, *trace_command, *command], directory, args.output,
                                       f"{shape}-{backend}-traced")
                if answer != expected:
                    raise ValueError(f"Different result in traced {shape} {backend}")
                opened, requested = reads(trace, roots[backend])
            page_count = page_bytes = directory_count = directory_bytes = manifest_bytes = None
            range_calls = range_bytes = None
            sqlite_misses = sqlite_page_bytes = None
            if backend == "sqlite" and args.sqlite_page_metrics:
                stem = f"{shape}-{backend}-pages"
                measured, _, _ = execute(pin + command, directory, args.output, stem,
                                         {**os.environ, "OSM_SQLITE_PAGE_METRICS": "1"})
                if measured != expected:
                    raise ValueError(f"Different result in measured {shape} {backend}")
                sqlite_misses, page_size = map(int, (args.output / f"{stem}.stderr").read_text().split())
                sqlite_page_bytes = sqlite_misses * page_size
            if backend == "projection-native":
                stem = f"{shape}-{backend}-ranges"
                measured, _, _ = execute(pin + command, directory, args.output, stem,
                                         {**os.environ, "SXML_PROJECTION_METRICS": "1"})
                if measured != expected:
                    raise ValueError(f"Different result in measured {shape} {backend}")
                ranges = [line.split("\t") for line in (args.output / f"{stem}.stderr").read_text().splitlines()]
                range_bytes = sum(int(byte_count) for _, byte_count, _ in ranges)
                range_calls = sum(int(call_count) for _, _, call_count in ranges)
            if backend in ("xml", "exi"):
                stats = [*command[:-1], "--param=metrics=yes", command[-1]]
                measured, _, _ = execute(pin + stats, EXAMPLE, args.output, f"{shape}-{backend}-pages")
                result = json.loads(measured)
                if result["answer"] != expected:
                    raise ValueError(f"Different result in measured {shape} {backend}")
                page_count = len(result["pages"])
                page_bytes = sum((roots[backend][0].parent / page).stat().st_size for page in result["pages"])
                directory_count = len(result["directories"])
                directory_bytes = sum((roots[backend][0].parent / page).stat().st_size
                                      for page in result["directories"])
                manifest_bytes = roots[backend][0].stat().st_size
            access.append((shape, backend, opened, requested, page_count, page_bytes,
                           directory_count, directory_bytes, manifest_bytes, range_calls, range_bytes,
                           sqlite_misses, sqlite_page_bytes))
            print(shape, backend, "verified", flush=True)

    def write(name, header, data):
        with (args.output / name).open("w") as stream:
            print(header, file=stream)
            for row in data:
                print(*("-" if value is None else value for value in row), sep="\t", file=stream)

    write("samples.tsv", "shape\tbackend\tcache\tsample\telapsed_ns\tpeak_RSS_KiB\tresident_before\tfile_pages", rows)
    write("summary.tsv", "shape\tbackend\tcache\tmedian_ns\tmin_ns\tmax_ns\tpeak_RSS_KiB\tmax_resident_before\tfile_pages", summary)
    write("reads.tsv", "shape\tbackend\tread_files\tread_bytes\tapp_pages\tapp_page_bytes"
          "\tdirectory_pages\tdirectory_bytes\tmanifest_bytes\tapp_range_calls\tapp_range_bytes"
          "\tsqlite_page_misses\tsqlite_miss_page_bytes", access)


if __name__ == "__main__":
    main()
