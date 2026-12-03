#!/usr/bin/env python3
"""Run the indexed XML/EXI example and publish complete generations."""
import argparse
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import tempfile
import uuid

EXAMPLE = Path(__file__).resolve().parent


def run(sxml, *arguments):
    subprocess.run([sxml, *arguments], cwd=EXAMPLE, check=True)


def build(sxml, args):
    source = args.source.resolve(strict=True)
    store = args.store.resolve()
    store.mkdir(parents=True, exist_ok=True)
    generation = "gen-" + uuid.uuid4().hex
    with tempfile.TemporaryDirectory(prefix=".build-", dir=store) as temporary:
        stage = Path(temporary)
        pages = stage / "pages"
        pages.mkdir()
        index = pages / "index.xml"
        entries = stage / "entries.xml"
        run(sxml, "transform", "--direct-xml",
            f"--result-directory={pages}", f"--output={entries}",
            f"--param=key={args.key}", f"--param=codec={args.codec}",
            f"--param=page-size={args.page_size}", f"--param=profile={args.profile}",
            "build.xsl", str(source))
        run(sxml, "transform", f"--result-directory={pages}", f"--output={index}",
            "directory.xsl", str(entries))
        run(sxml, "xquery", "--allow-file-access", f"--param=manifest={index.as_uri()}", "validate.xq")
        current = stage / "CURRENT"
        current.write_text(generation + "\n", encoding="ascii")
        pages.rename(store / generation)
        # Readers resolve CURRENT once and old generations remain available.
        os.replace(current, store / "CURRENT")
    print(generation)


def query(sxml, args):
    store = args.store.resolve(strict=True)
    generation = args.generation
    if generation is None:
        generation = (store / "CURRENT").read_text(encoding="ascii").strip()
    if not re.fullmatch(r"gen-[0-9a-f]{32}", generation):
        raise ValueError("Invalid generation name")
    index = store / generation / "index.xml"
    run(sxml, "xquery", f"--param=manifest={index.as_uri()}",
        f"--param=operation={args.operation}", f"--param=id={args.id}",
        f"--param=name={args.name}", f"--param=namespace={args.namespace}",
        "--param=metrics=" + ("yes" if args.metrics else "no"), "query.xq")


def interrupted(signum, frame):
    raise KeyboardInterrupt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sxml", default="sxml")
    commands = parser.add_subparsers(dest="command", required=True)
    builder = commands.add_parser("build")
    builder.add_argument("source", type=Path)
    builder.add_argument("store", type=Path)
    builder.add_argument("--codec", choices=("xml", "exi"), default="xml")
    builder.add_argument("--profile", choices=("generic", "osm"), default="generic")
    builder.add_argument("--key", default="id")
    builder.add_argument("--page-size", type=int, choices=range(1, 8193), default=512, metavar="1..8192")
    reader = commands.add_parser("query")
    reader.add_argument("store", type=Path)
    reader.add_argument("operation", choices=("lookup", "join"))
    reader.add_argument("--id", type=int)
    reader.add_argument("--name", default="node")
    reader.add_argument("--namespace", default="")
    reader.add_argument("--generation")
    reader.add_argument("--metrics", action="store_true")
    args = parser.parse_args()
    program = shutil.which(args.sxml)
    if program is None:
        parser.error(f"Cannot find {args.sxml}")
    sxml = str(Path(program).resolve())
    signal.signal(signal.SIGTERM, interrupted)
    try:
        if args.command == "build":
            build(sxml, args)
        else:
            if args.operation == "lookup" and args.id is None:
                parser.error("lookup requires --id")
            if args.id is None:
                args.id = 0
            query(sxml, args)
    except KeyboardInterrupt:
        parser.exit(130, "Interrupted\n")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
