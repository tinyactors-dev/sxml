"""Run from this directory with SXML set to the CLI path."""
import os
import subprocess
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

sxml = os.environ.get("SXML", "sxml")


def run(*args):
    return subprocess.run([sxml, *args], check=True, stdout=subprocess.PIPE).stdout


def options(verbose, jobs, *files):
    return ("options", str(verbose).lower(), str(jobs), list(files))


def error(code, word, offset):
    return ("diagnostic", code, str(word), str(offset))


cases = [
    ([], options(False, 1)),
    ([""], options(False, 1, 1)),
    (["-v", "--jobs=04", "Ada Lovelace.txt", "", "--", "--draft"], options(True, 4, 3, 4, 6)),
    (["--verbose", "-v", "--jobs", "8", "--jobs=2"], options(True, 2)),
    (["-", "--", "-v", "--", ""], options(False, 1, 1, 3, 4, 5)),
    (["--jobs=64"], options(False, 64)),
    (["--jobs"], error("missing-jobs", 1, 6)),
    (["--jobs="], error("jobs-syntax", 1, 7)),
    (["--jobs", ""], error("jobs-syntax", 2, 0)),
    (["--jobs", "--"], error("jobs-syntax", 2, 0)),
    (["--jobs=0"], error("jobs-range", 1, 7)),
    (["--jobs", "65"], error("jobs-range", 2, 0)),
    (["--jobs=123"], error("jobs-syntax", 1, 7)),
    (["--jobs=４"], error("jobs-syntax", 1, 7)),
    (["--jobs=2x"], error("jobs-syntax", 1, 7)),
    (["名", "-x", "--jobs=0"], error("unknown-option", 2, 0)),
    (["Ada Lovelace", "Ada", "Lovelace", "", "  "], options(False, 1, 1, 2, 3, 4, 5)),
]
with tempfile.TemporaryDirectory() as tmp:
    words, events, result = [Path(tmp) / name for name in ("words.xml", "events.xml", "result.xml")]
    for argv, expected in cases:
        fixture = ET.Element("argv")
        for value in argv:
            ET.SubElement(fixture, "word").text = value
        ET.ElementTree(fixture).write(words, encoding="utf-8")
        events.write_bytes(run("xquery", "--context-item=" + str(words), "fixture.xq"))
        result.write_bytes(run("transform", "result.xsl", str(events)))
        run("validate", "--schema=result.xsd", str(result))
        root = ET.parse(result).getroot()
        if root.tag == "options":
            actual = (root.tag, root.get("verbose"), root.get("jobs"), [int(f.get("word")) for f in root])
        else:
            actual = (root.tag, root.get("code"), root.get("word"), root.get("offset"))
        assert actual == expected, (argv, actual, expected)
print(f"{len(cases)} cases passed, including output schema validation")
