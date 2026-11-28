#!/usr/bin/env python3
"""Writes third_party/qtspecs/function-sections.xml: for every function of
the specifications the reference covers, the spec section it is in (the
chapter and section headings around its <?function prefix:name?> head).

The website's function reference (tools/reference/build.py) groups its
table of contents by these sections. Run it after updating
third_party/qtspecs (qtspecs.commit) from a checkout of qt4cg/qtspecs at
that commit:

    tools/reference/extract_sections.py PATH/TO/qtspecs
"""
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCES = [
    ("xpath-functions-40", "specifications/xpath-functions-40/src/xpath-functions.xml"),
    ("xslt-40", "specifications/xslt-40/src/xslt.xml"),
    ("expath-binary-40", "specifications/expath-binary/src/binary-functions.xml"),
    ("expath-file-40", "specifications/expath-file/src/file-functions.xml"),
]
DIV = re.compile(r"div[1-5]$")


def head_text(div):
    head = div.find("head")
    if head is None:
        return ""
    return " ".join("".join(head.itertext()).split())


def function_of(div):
    head = div.find("head")
    if head is None:
        return None
    # ElementTree drops processing instructions unless asked for; the
    # parser below keeps them as ET.ProcessingInstruction elements.
    for child in head:
        if child.tag is ET.ProcessingInstruction and child.text.startswith("function "):
            return child.text.split()[1]
    return None


def walk(div, path, out):
    name = function_of(div)
    if name is not None:
        out.append((name, path[:]))
        return
    for child in div:
        if isinstance(child.tag, str) and DIV.match(child.tag):
            walk(child, path + [(child.get("id", ""), head_text(child))], out)


def main():
    checkout = Path(sys.argv[1])
    root = ET.Element("function-sections")
    root.set("source", "qt4cg/qtspecs")
    root.set("commit", (ROOT / "third_party/qtspecs.commit").read_text().strip())
    for spec, relative in SOURCES:
        parser = ET.XMLParser(target=ET.TreeBuilder(insert_pis=True))
        text = (checkout / relative).read_text(encoding="utf-8")
        # Comments (some hold "--") and entity references the documents
        # declare in the DTD we do not load.
        text = re.sub(r"<!--.*?-->", "", text, flags=re.S)
        # Entity references the documents declare in DTDs we do not load.
        start = text.find("<!DOCTYPE")
        if start >= 0:
            bracket = text.find("[", start)
            close = text.find(">", start)
            end = text.find("]>", start) + 2 if 0 <= bracket < close else close + 1
            text = text[:start] + text[end:]
        text = re.sub(r"&(?!(amp|lt|gt|quot|apos|#\d+|#x[0-9a-fA-F]+);)[A-Za-z0-9._-]+;", "", text)
        document = ET.fromstring(text, parser=parser)
        found = []
        for div in document.iter():
            if isinstance(div.tag, str) and div.tag == "div1":
                walk(div, [(div.get("id", ""), head_text(div))], found)
        spec_element = ET.SubElement(root, "spec", name=spec)
        for name, path in found:
            function = ET.SubElement(spec_element, "function", name=name)
            for section_id, title in path:
                ET.SubElement(function, "section", id=section_id).text = title
        print(f"{spec}: {len(found)} functions", file=sys.stderr)
    ET.indent(root)
    output = ROOT / "third_party/qtspecs/function-sections.xml"
    output.write_text('<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n")


if __name__ == "__main__":
    main()
