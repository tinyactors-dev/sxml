"""From the package root: SXML=/path/to/sxml python codegen/check-js.py"""
import itertools
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET

package = Path.cwd()
backend = package / "codegen"
sxml = os.environ.get("SXML", "sxml")
cases = [argv for argv, _ in runpy.run_path("check.py")["cases"]]
words = ["--", "--jobs", "--jobs=2", "--jobs=65", "09", "-", "-v", "", "a b", "東京"]
cases.extend(map(list, itertools.product(words, repeat=2)))


def execute(root, *args):
    return subprocess.check_output([sxml, *map(str, args)], cwd=root)


def compare(root, work, inputs):
    ir, js = work / "plan.xml", work / "parser.mjs"
    ir.write_bytes(execute(root, "xquery", "--context-item=app.xml", backend / "lower.xq"))
    js.write_bytes(execute(root, "transform", backend / "emit-js.xsl", ir))
    runner = """
        import {parse_args} from './parser.mjs';
        import {readFileSync} from 'node:fs';
        const enc = new TextEncoder();
        const results = JSON.parse(readFileSync(0, 'utf8')).map(argv => {
          const r = parse_args(argv.map(s => enc.encode(s)));
          if (r.kind === 'options') r.files = Array.from(r.files);
          return r;
        });
        console.log(JSON.stringify(results));
    """
    actual = json.loads(subprocess.check_output(
        ["node", "--input-type=module", "-e", runner], cwd=work, input=json.dumps(inputs).encode()))
    fixture, events = work / "argv.xml", work / "events.xml"
    for argv, result in zip(inputs, actual, strict=True):
        doc = ET.Element("argv")
        for w in argv:
            ET.SubElement(doc, "word").text = w
        ET.ElementTree(doc).write(fixture, encoding="utf-8")
        events.write_bytes(execute(root, "xquery", "--context-item=" + str(fixture), "fixture.xq"))
        xml = ET.fromstring(execute(root, "transform", "result.xsl", events))
        if xml.tag == "options":
            expected = dict(kind=xml.tag, jobs=int(xml.get("jobs")), verbose=xml.get("verbose") == "true",
                            files=[int(f.get("word")) for f in xml])
        else:
            expected = dict(kind=xml.tag, code=xml.get("code"), word=int(xml.get("word")), offset=int(xml.get("offset")))
        assert result == expected, (argv, result, expected)


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    compare(package, work, cases)
    print(f"{len(cases)} JS/reference comparisons passed")
    variant = work / "variant"
    variant.mkdir()
    for name in ["app.xml", "count.ixml", "args.xqm", "result.xsl", "result.xsd", "fixture.xq"]:
        shutil.copy(package / name, variant / name)
    changes = [("app.xml", ">-v<", ">-q<"),
               ("count.ixml", "digit, digit?", "digit, digit?, digit?"),
               ("result.xsl", "(@default-jobs, jobs/@value)[last()]", "(jobs/@value, @default-jobs)[1]")]
    for name, old, new in changes:
        path = variant / name
        source = path.read_text()
        assert old in source
        path.write_text(source.replace(old, new))
    variants = [["-q"], ["-v"], ["--jobs=004"], ["--jobs=004", "--jobs", "08"],
                ["--jobs=004", "--jobs=065"]]
    compare(variant, work, variants)
    print(f"{len(variants)} modified-package JS/reference comparisons passed")
