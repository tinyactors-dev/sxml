#!/usr/bin/env python3
"""Builds the function reference of sxml.tinyactors.dev (website/reference;
D335).

The reference is the join of three inventories, none typed by hand:

  the specifications  every function of F&O 4.0, XSLT 4.0, EXPath Binary
                      4.0 and EXPath File 4.0, from their function catalogs
                      (third_party/qtspecs, pinned by qtspecs.commit), with
                      the spec section of each (function-sections.xml);
  the registry        every function sxml registers, written by
                      sxml-function-registry (tests/reference);
  the evidence        the QT4 test sets that test each function (from a run
                      of tools/run-qt4.sh, summarized into
                      website/reference/data/qt4.xml by `build.py evidence`),
                      and the examples of the specifications, run here with
                      the sxml program.

Developer prose is written by hand, one file per function, in
website/reference/source/PREFIX/NAME.xml (schema:
website/reference/source/entry.xsd; how to write one:
website/reference/AUTHORING.md). Every example in it is run with sxml and
must give its expected result.

Outputs (all committed, so the site builds without a C toolchain):

  website/public/reference/functions.xml   the machine-readable reference
                                           (schema functions.xsd beside it)
  website/reference/index.md               the progress page
  website/reference/PREFIX/NAME.md          one page per function
  website/reference/sidebar.json           the table of contents
  website/reference/data/progress.xml      one snapshot per change in counts

Usage:
  tools/reference/build.py evidence [--xp DIR] [--xq DIR] [--xt DIR]
      summarize QT4 and XSLT runs (default build/qt4-run, build/qt4-run-xq, build/xt-run)
  tools/reference/build.py build
      write every output
  tools/reference/build.py check [--complete]
      build in memory and fail when an output differs from the committed
      one, an entry is malformed, an entry's example fails, or the registry
      has a function the reference does not know; --complete also fails
      for every function without an entry
  tools/reference/build.py entry PREFIX:NAME
      check one entry and print what sxml prints for each of its examples

Needs the release build: build/release/apps/sxml and
build/release/tests/reference/sxml-function-registry (SXML and
SXML_FUNCTION_REGISTRY override them).
"""

from __future__ import annotations

import argparse
import concurrent.futures
import datetime
import hashlib
import html
import json
import os
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
QTSPECS = ROOT / "third_party/qtspecs"
WEBSITE = ROOT / "website"
REFERENCE = WEBSITE / "reference"
SOURCE = REFERENCE / "source"
DATA = REFERENCE / "data"
PUBLIC = WEBSITE / "public/reference"
CACHE = ROOT / "build/reference-cache.json"

FOS = "{http://www.w3.org/xpath-functions/spec/namespace}"
FOTS = "{http://www.w3.org/2010/09/qt-fots-catalog}"
ENTRY_NS = "urn:sxml:reference:entry"
OUT_NS = "urn:sxml:reference"

SPECS = {
    "xpath-functions-40": {
        "title": "XPath and XQuery Functions and Operators 4.0",
        "short": "F&O 4.0",
        "catalog": "xpath-functions-40-function-catalog.xml",
        "url": "https://qt4cg.org/specifications/xpath-functions-40/Overview.html",
        "default_prefix": "fn",
    },
    "xslt-40": {
        "title": "XSLT 4.0",
        "short": "XSLT 4.0",
        "catalog": "xslt-40-function-catalog.xml",
        "url": "https://qt4cg.org/specifications/xslt-40/Overview.html",
        "default_prefix": "fn",
    },
    "expath-binary-40": {
        "title": "EXPath Binary Module 4.0",
        "short": "EXPath Binary 4.0",
        "catalog": "expath-binary-function-catalog.xml",
        "url": "https://qt4cg.org/specifications/expath-binary-40/Overview.html",
        "default_prefix": "bin",
    },
    "expath-file-40": {
        "title": "EXPath File Module 4.0",
        "short": "EXPath File 4.0",
        "catalog": "expath-file-function-catalog.xml",
        "url": "https://qt4cg.org/specifications/expath-file-40/Overview.html",
        "default_prefix": "file",
    },
}

# The prefixes the reference writes names with, and the namespaces they
# stand for. sxml binds the same prefixes by default.
NAMESPACES = {
    "fn": "http://www.w3.org/2005/xpath-functions",
    "map": "http://www.w3.org/2005/xpath-functions/map",
    "array": "http://www.w3.org/2005/xpath-functions/array",
    "math": "http://www.w3.org/2005/xpath-functions/math",
    "bin": "http://expath.org/ns/binary",
    "file": "http://expath.org/ns/file",
    "exsl": "http://exslt.org/common",
    "tree-sitter": "urn:sxml:tree-sitter",
    "exi": "urn:sxml:exi",
    "graph": "urn:sxml:graph",
    "lex": "urn:sxml:lex",
}
PREFIX_OF = {uri: prefix for prefix, uri in NAMESPACES.items()}
# The order of the namespaces in the table of contents.
PREFIX_ORDER = ["fn", "map", "array", "math", "bin", "file", "exsl", "tree-sitter", "exi", "graph", "lex"]

# A summary must be short: the page is for developers, who read the
# specification for the rules.
SUMMARY_MAXIMUM = 400
EXAMPLE_TIMEOUT = 20


class ReferenceError(Exception):
    pass


# ---------------------------------------------------------------- Text


def plain(element) -> str:
    """The text of a spec element as Markdown inline text: <code> becomes
    `code`, everything else its text, whitespace collapsed."""
    if element is None:
        return ""
    parts = []

    def visit(node):
        tag = node.tag.split("}")[-1] if isinstance(node.tag, str) else ""
        if tag in ("code", "function", "var") and isinstance(node.tag, str):
            text = " ".join("".join(node.itertext()).split())
            if tag == "var":
                parts.append(f"*{text}*")
            else:
                parts.append(f"`{text}`")
        else:
            if node.text:
                parts.append(node.text)
            for child in node:
                visit(child)
                if child.tail:
                    parts.append(child.tail)
            return
        return

    if element.text:
        parts.append(element.text)
    for child in element:
        visit(child)
        if child.tail:
            parts.append(child.tail)
    return " ".join("".join(parts).split())


def markdown_text(text: str) -> str:
    """Escapes inline Markdown text for VitePress: < outside code spans,
    and the {{ }} Vue would read as interpolation."""
    pieces = re.split(r"(`[^`]*`)", text)
    out = []
    for piece in pieces:
        if piece.startswith("`") and piece.endswith("`") and len(piece) >= 2:
            out.append(piece)
        else:
            out.append(piece.replace("<", "&lt;").replace("{{", "&#123;&#123;").replace("}}", "&#125;&#125;"))
    return "".join(out)


def slug(function_id: str) -> str:
    prefix, name = function_id.split(":", 1)
    return f"{prefix}/{name}"


# --------------------------------------------------------------- Model


@dataclass
class Parameter:
    name: str
    type: str
    required: bool
    default: str = ""


@dataclass
class Signature:
    parameters: list[Parameter]
    result: str

    @property
    def minimum(self) -> int:
        return sum(1 for p in self.parameters if p.required)

    @property
    def maximum(self) -> int:
        return len(self.parameters)


@dataclass
class SpecExample:
    expression: str
    expected: str | None  # an expression, or None for an error
    error_code: str | None
    variables: list[tuple[str, str]]  # (name, XQuery expression)
    runnable: bool
    reason: str = ""
    normalizes_whitespace: bool = False


@dataclass
class Function:
    id: str
    prefix: str
    local: str
    namespace: str
    spec: str | None  # None: an sxml extension
    anchor: str = ""
    sections: list[tuple[str, str]] = field(default_factory=list)
    signatures: list[Signature] = field(default_factory=list)
    spec_summary: str = ""
    spec_examples: list[SpecExample] = field(default_factory=list)
    # From the registry.
    rows: list[dict] = field(default_factory=list)
    # From the entry.
    entry: dict | None = None
    # Computed.
    evidence: dict = field(default_factory=dict)
    example_results: list[dict] = field(default_factory=list)
    entry_results: list[dict] = field(default_factory=list)
    differences: list[str] = field(default_factory=list)
    type_notes: list[str] = field(default_factory=list)


# ----------------------------------------------------------- The specs


# The position of each function in its specification, for the order of
# the table of contents.
DOCUMENT_ORDER: dict[str, int] = {}


def load_sections() -> dict[str, list[tuple[str, str]]]:
    root = ET.parse(QTSPECS / "function-sections.xml").getroot()
    sections = {}
    for spec in root.findall("spec"):
        for function in spec.findall("function"):
            path = [(s.get("id"), s.text or "") for s in function.findall("section")]
            sections[(spec.get("name"), function.get("name"))] = path
            DOCUMENT_ORDER.setdefault(function.get("name"), len(DOCUMENT_ORDER))
    return sections


def variable_declarations(scope_variables: dict[str, tuple[str, str]], use: str):
    declared = []
    for variable_id in use.split():
        if variable_id not in scope_variables:
            return None
        declared.append(scope_variables[variable_id])
    return declared


def read_variable(variable) -> tuple[str, str] | None:
    name = variable.get("name")
    if variable.get("select"):
        return (name, variable.get("select"))
    text = (variable.text or "").strip()
    if not text:
        return None
    if variable.get("as", "").startswith(("element", "document", "node")) or text.startswith("<"):
        # The value is XML; in XQuery it is a direct constructor.
        return (name, text)
    return (name, text)


def load_errata() -> dict[tuple[str, str], str]:
    """tools/reference/spec-errata.xml: (function, expression) -> why the
    specification's example is wrong."""
    root = ET.parse(ROOT / "tools/reference/spec-errata.xml").getroot()
    return {
        (erratum.get("function"), erratum.get("expression").strip()): " ".join("".join(erratum.itertext()).split())
        for erratum in root.findall("erratum")
    }


def load_spec_functions() -> dict[str, Function]:
    sections = load_sections()
    errata = load_errata()
    used_errata = set()
    functions: dict[str, Function] = {}
    for spec_name, spec in SPECS.items():
        root = ET.parse(QTSPECS / spec["catalog"]).getroot()
        global_variables = {}
        holder = root.find(FOS + "global-variables")
        if holder is not None:
            for variable in holder.findall(FOS + "variable"):
                value = read_variable(variable)
                if value is not None:
                    global_variables[variable.get("id")] = value
        for element in root.findall(FOS + "function"):
            prefix = element.get("prefix") or spec["default_prefix"]
            if prefix == "op":
                continue  # operators, not functions: a later kind
            local = element.get("name")
            function_id = f"{prefix}:{local}"
            if function_id in functions:
                raise ReferenceError(f"{function_id} is in two specifications")
            path = sections.get((spec_name, function_id))
            if path is None:
                raise ReferenceError(f"{function_id}: no section in function-sections.xml")
            anchor_id = path[-1][0]
            function = Function(
                id=function_id,
                prefix=prefix,
                local=local,
                namespace=NAMESPACES[prefix],
                spec=spec_name,
                anchor=f"{spec['url']}#{anchor_id}",
                sections=[(sid, title) for sid, title in path[:-1] if title],
                spec_summary=plain(element.find(FOS + "summary/p")) or plain(element.find(FOS + "summary")),
            )
            for proto in element.iter(FOS + "proto"):
                parameters = []
                for arg in proto.findall(FOS + "arg"):
                    default = arg.get("default")
                    type_text = arg.get("type")
                    if arg.get("type-ref"):
                        type_text = f"fn:{arg.get('type-ref')}{arg.get('type-ref-occurs', '')}"
                    parameters.append(
                        Parameter(
                            name=arg.get("name"),
                            type=" ".join((type_text or "item()*").split()),
                            required=default is None,
                            default=default or "",
                        )
                    )
                result_text = proto.get("return-type")
                if proto.get("return-type-ref"):
                    result_text = f"fn:{proto.get('return-type-ref')}{proto.get('return-type-ref-occurs', '')}"
                function.signatures.append(Signature(parameters=parameters, result=" ".join((result_text or "item()*").split())))
            examples = element.find(FOS + "examples")
            if examples is not None:
                local_variables = dict(global_variables)
                for variable in examples.iter(FOS + "variable"):
                    value = read_variable(variable)
                    if value is not None and variable.get("id"):
                        local_variables[variable.get("id")] = value
                for test in examples.iter(FOS + "test"):
                    example = read_spec_test(test, local_variables)
                    reason = errata.get((function_id, example.expression.strip()))
                    if reason is not None:
                        used_errata.add((function_id, example.expression.strip()))
                        example.runnable = False
                        example.reason = f"an erratum in the specification: {reason}"
                    function.spec_examples.append(example)
            functions[function_id] = function
    unused = set(errata) - used_errata
    if unused:
        raise ReferenceError(f"tools/reference/spec-errata.xml names examples the catalogs do not have: {sorted(unused)}")
    return functions


def read_spec_test(test, variables) -> SpecExample:
    expression = " ".join("".join(test.find(FOS + "expression").itertext()).split()) if test.find(FOS + "expression") is not None else ""
    expression = "".join(test.find(FOS + "expression").itertext()).strip()
    result = test.find(FOS + "result")
    error = test.find(FOS + "error-result")
    declared = variable_declarations(variables, test.get("use", "")) if test.get("use") else []
    example = SpecExample(
        expression=expression,
        expected="".join(result.itertext()).strip() if result is not None else None,
        error_code=error.get("error-code") if error is not None else None,
        variables=declared or [],
        runnable=True,
        normalizes_whitespace=result is not None and result.get("normalize-space") == "true",
    )
    reasons = []
    if declared is None:
        reasons.append("uses a variable the catalog does not define")
    if test.get("spec") and test.get("spec") not in ("XQuery", "XPath", "XP", "XQ"):
        reasons.append(f"only for {test.get('spec')}")
    for attribute in ("implicit-timezone", "default-collation", "schema-aware", "xslt-version"):
        if test.get(attribute):
            reasons.append(f"needs {attribute}")
    if result is not None and (result.get("narrative") == "true" or result.get("approx") == "true"):
        reasons.append("the expected result is prose or approximate")
    if test.find(FOS + "test-assertion") is not None:
        reasons.append("needs a QT4 assertion")
    if result is None and error is None:
        reasons.append("no expected result")
    if result is not None and result.get("allow-permutation") == "true":
        reasons.append("any order allowed")
    postamble = text_of(test.find(FOS + "postamble"))
    if postamble.startswith("The result refers to a Windows system") and os.name != "nt":
        reasons.append("requires Windows path semantics")
    if postamble.startswith("The result refers to a UNIX-based system") and os.name == "nt":
        reasons.append("requires POSIX path semantics")
    if reasons:
        example.runnable = False
        example.reason = "; ".join(reasons)
    return example


# ------------------------------------------------------------ Registry


def registry_program() -> Path:
    return Path(os.environ.get("SXML_FUNCTION_REGISTRY", ROOT / "build/release/tests/reference/sxml-function-registry"))


def sxml_program() -> Path:
    return Path(os.environ.get("SXML", ROOT / "build/release/apps/sxml"))


def load_registry() -> list[dict]:
    program = registry_program()
    if not program.exists():
        raise ReferenceError(f"{program} does not exist: cmake --build --preset release --target sxml_function_registry")
    output = subprocess.run([str(program)], check=True, capture_output=True).stdout
    root = ET.fromstring(output)
    rows = []
    for element in root.findall("function"):
        rows.append(
            {
                "namespace": element.get("namespace"),
                "local": element.get("name"),
                "source": element.get("source"),
                "languages": element.get("languages").split(),
                "variadic": element.get("variadic") == "true",
                "parameters": [
                    Parameter(name=p.get("name"), type=" ".join(p.get("type").split()), required=p.get("default") == "required", default=p.get("default"))
                    for p in element.findall("parameter")
                ],
                "result": " ".join(element.find("result").get("type").split()),
            }
        )
    return rows


# ------------------------------------------------------------- Entries


def entry_path(function_id: str) -> Path:
    prefix, name = function_id.split(":", 1)
    return SOURCE / prefix / f"{name}.xml"


def text_of(element) -> str:
    if element is None:
        return ""
    return " ".join("".join(element.itertext()).split())


def block_text(element) -> str:
    """The text of an example's code, indentation kept, outer blank lines
    and common indentation removed."""
    if element is None:
        return ""
    lines = "".join(element.itertext()).split("\n")
    while lines and not lines[0].strip():
        lines.pop(0)
    while lines and not lines[-1].strip():
        lines.pop()
    indents = [len(line) - len(line.lstrip()) for line in lines if line.strip()]
    common = min(indents) if indents else 0
    return "\n".join(line[common:].rstrip() for line in lines)


CONTEXT_ELEMENT = re.compile(r"<context(?:\s[^>]*)?>(.*?)</context>", re.S)
CDATA = re.compile(r"\s*<!\[CDATA\[(.*?)\]\]>\s*", re.S)


def context_documents(path: Path) -> list[str]:
    """The <context> elements of an entry, in order, as the text the file
    holds: reserializing parsed nodes would drop namespace declarations
    that only a QName in content uses, and rename prefixes. Text written as
    CDATA is taken as it is."""
    texts = []
    for match in CONTEXT_ELEMENT.finditer(path.read_text(encoding="utf-8")):
        raw = match.group(1)
        cdata = CDATA.fullmatch(raw)
        text = cdata.group(1) if cdata else raw
        lines = text.split("\n")
        while lines and not lines[0].strip():
            lines.pop(0)
        while lines and not lines[-1].strip():
            lines.pop()
        indents = [len(line) - len(line.lstrip()) for line in lines if line.strip()]
        common = min(indents) if indents else 0
        texts.append("\n".join(line[common:].rstrip() for line in lines))
    return texts


def load_entry(path: Path) -> dict:
    problems = []
    try:
        root = ET.parse(path).getroot()
    except ET.ParseError as error:
        raise ReferenceError(f"{path.relative_to(ROOT)}: not well-formed: {error}")
    q = lambda name: f"{{{ENTRY_NS}}}{name}"
    if root.tag != q("function"):
        raise ReferenceError(f"{path.relative_to(ROOT)}: the root must be {{{ENTRY_NS}}}function")
    allowed = {"summary", "usage", "example", "note", "deviation", "see-also", "signature", "extension"}
    for child in root:
        name = child.tag.split("}")[-1]
        if not child.tag.startswith(f"{{{ENTRY_NS}}}") or name not in allowed:
            problems.append(f"unknown element {child.tag}")
    summary = text_of(root.find(q("summary")))
    if not summary:
        problems.append("no <summary>")
    elif len(summary) > SUMMARY_MAXIMUM:
        problems.append(f"<summary> is {len(summary)} characters; at most {SUMMARY_MAXIMUM}")
    examples = []
    contexts = iter(context_documents(path))
    for example in [child for child in root if child.tag in (q("example"), q("deviation"))]:
        kind = "deviation" if example.tag == q("deviation") else "example"
        expression = block_text(example.find(q("expression")))
        stylesheet = block_text(example.find(q("stylesheet")))
        result = example.find(q("result"))
        output = example.find(q("output"))
        error = example.find(q("error"))
        if bool(expression) == bool(stylesheet):
            problems.append(f"an <{kind}> needs exactly one of <expression> or <stylesheet>")
            continue
        expected = result if expression else output
        if (expected is None) == (error is None):
            want = "<result>" if expression else "<output>"
            problems.append(f"an <{kind}> needs exactly one of {want} or <error code=...>")
            continue
        examples.append(
            {
                "title": text_of(example.find(q("title"))),
                "expression": expression or None,
                "stylesheet": stylesheet or None,
                "expected": block_text(expected) if expected is not None else None,
                "error_code": error.get("code") if error is not None else None,
                "context": next(contexts) if example.find(q("context")) is not None else None,
                "variables": [(v.get("name"), block_text(v)) for v in example.findall(q("variable"))],
                # For a <deviation>: what the specification says instead;
                # its expected result is what sxml does today.
                "deviation": text_of(example.find(q("description"))) if kind == "deviation" else None,
            }
        )
        if kind == "deviation" and not examples[-1]["deviation"]:
            problems.append("a <deviation> needs a <description> of what the specification says")
    if not [e for e in examples if e["deviation"] is None]:
        problems.append("no <example>")
    extension = root.find(q("extension"))
    entry = {
        "path": path,
        "name": root.get("name"),
        "summary": summary,
        "usage": [text_of(u) for u in root.findall(q("usage"))],
        "notes": [text_of(n) for n in root.findall(q("note"))],
        "see_also": text_of(root.find(q("see-also"))).split(),
        "examples": examples,
        "extension": {
            "title": extension.get("title", ""),
            "url": extension.get("url", ""),
        }
        if extension is not None
        else None,
    }
    if problems:
        raise ReferenceError(f"{path.relative_to(ROOT)}: " + "; ".join(problems))
    return entry


def load_entries() -> dict[str, dict]:
    entries = {}
    errors = []
    if not SOURCE.exists():
        return entries
    for path in sorted(SOURCE.glob("*/*.xml")):
        prefix = path.parent.name
        function_id = f"{prefix}:{path.stem}"
        try:
            entry = load_entry(path)
        except ReferenceError as error:
            errors.append(str(error))
            continue
        if entry["name"] != function_id:
            errors.append(f"{path.relative_to(ROOT)}: name=\"{entry['name']}\" must be {function_id}")
            continue
        entries[function_id] = entry
    if errors:
        raise ReferenceError("\n".join(errors))
    return entries


# ---------------------------------------------------------- Evidence


# XSLT 4.0 test sets (third_party/xslt40-test) named for an instruction,
# not a function, that test XSLT functions; the sets named for a function
# (key, current, copy-of, ...) need no entry.
XT40_SETS = {
    "apply-templates-fn": ["fn:apply-templates"],
    "accumulator": ["fn:accumulator-before", "fn:accumulator-after"],
    "for-each-group": ["fn:current-group", "fn:current-grouping-key"],
    "merge": ["fn:current-merge-group", "fn:current-merge-key", "fn:current-merge-key-array"],
    "regex": ["fn:regex-group", "fn:regex-groups"],
}
# The QT4 test set of the EXPath File functions, whose test cases are
# named EXPath-file-<function in camel case><variant>-<number>.
EXPATH_FILE_SET = "expath-file"
COUNT_KEYS = ("pass", "fail", "error", "not-run", "wrong-error")


def expath_file_function(test_case: str, names: list[str]) -> str | None:
    text = test_case.removeprefix("EXPath-file-")
    text = re.sub(r"-\d+$", "", text)
    text = re.sub(r"(?<=[a-z])(?=[A-Z])", "-", text).lower()
    best = None
    for name in names:
        if text == name or text.startswith(name + "-") or re.fullmatch(re.escape(name) + r"\d*", text):
            if best is None or len(name) > len(best):
                best = name
    return best


def summarize_runs(directories: list[Path]) -> ET.Element:
    """website/reference/data/qt4.xml from runs of tools/run-qt4.sh and
    tools/run-xslt.sh: per test set, its spec links and its counts per
    specification; for the EXPath File test set, its counts per function."""
    catalog = ET.parse(ROOT / "third_party/qt4tests/catalog.xml").getroot()
    files = {ts.get("name"): ts.get("file") for ts in catalog.iter(FOTS + "test-set")}
    xslt_catalog = ET.parse(ROOT / "third_party/xslt40-test/catalog.xml").getroot()
    xslt_files = {ts.get("name"): ts.get("file") for ts in xslt_catalog.iter() if isinstance(ts.tag, str) and ts.tag.endswith("}test-set")}
    file_names = sorted(
        f.get("name") for f in ET.parse(QTSPECS / SPECS["expath-file-40"]["catalog"]).getroot().findall(FOS + "function")
    )
    root = ET.Element("qt4-evidence")
    root.set("suite-commit", (ROOT / "third_party/qt4tests.commit").read_text().strip())
    root.set("xslt-suite-commit", (ROOT / "third_party/xslt40-test.commit").read_text().strip())
    sets: dict[str, dict] = {}
    parts: dict[str, dict] = {}
    failures: dict[tuple[str, str], list[tuple[str, str, str]]] = {}
    for directory in directories:
        for spec_directory in sorted(p for p in directory.iterdir() if p.is_dir() and re.fullmatch(r"X[PQT]40", p.name)):
            spec = spec_directory.name
            for report in sorted(spec_directory.glob("*.json")):
                data = json.loads(report.read_text())
                for test in data["tests"]:
                    outcome = test["outcome"]
                    if outcome not in COUNT_KEYS:
                        raise ReferenceError(f"{report}: unknown outcome {outcome}")
                    counts_of_set = sets.setdefault(test["test_set"], {}).setdefault(spec, dict.fromkeys(COUNT_KEYS, 0))
                    counts_of_set[outcome] += 1
                    if outcome in ("fail", "error"):
                        fingerprint = hashlib.sha256(test["reason"].encode()).hexdigest()
                        failures.setdefault((test["test_set"], spec), []).append((test["test_case"], outcome, fingerprint))
                    if test["test_set"] == EXPATH_FILE_SET:
                        name = expath_file_function(test["test_case"], file_names)
                        if name is not None:
                            parts.setdefault(name, {}).setdefault(spec, dict.fromkeys(COUNT_KEYS, 0))[outcome] += 1
            run_file = directory / "run.txt"
            if run_file.exists():
                run = ET.SubElement(root, "run", spec=spec)
                for line in run_file.read_text().splitlines():
                    if " " in line:
                        key, value = line.split(" ", 1)
                        run.set(key, value)
    for name in sorted(sets):
        file = files.get(name) if "XT40" not in sets[name] else None
        links = []
        if file:
            test_set = ET.parse(ROOT / "third_party/qt4tests" / file).getroot()
            links = [link.get("idref") for link in test_set.findall(FOTS + "link") if link.get("type") == "spec" and link.get("idref")]
        element = ET.SubElement(root, "test-set", name=name, links=" ".join(links))
        if "XT40" in sets[name]:
            element.set("suite", "xslt40")
            element.set("file", xslt_files.get(name, ""))
        for spec, counts_of_set in sorted(sets[name].items()):
            result = ET.SubElement(element, "result", spec=spec, **{k: str(v) for k, v in counts_of_set.items()})
            for case, outcome, fingerprint in sorted(failures.get((name, spec), [])):
                ET.SubElement(result, "failure", case=case, outcome=outcome, fingerprint=fingerprint)
        if name == EXPATH_FILE_SET:
            for function_name in sorted(parts):
                part = ET.SubElement(element, "part", function=f"file:{function_name}")
                for spec, counts_of_part in sorted(parts[function_name].items()):
                    result = ET.SubElement(part, "result", spec=spec, **{k: str(v) for k, v in counts_of_part.items()})
                    for case, outcome, fingerprint in sorted(failures.get((name, spec), [])):
                        if expath_file_function(case, file_names) == function_name:
                            ET.SubElement(result, "failure", case=case, outcome=outcome, fingerprint=fingerprint)
    ET.indent(root)
    return root


def test_set_evidence(element, test_set: str, discrepancies: dict) -> dict:
    """Report the counts of the broadest run and check failures in every run."""
    best = None
    implementation_failures = 0
    explained: dict[tuple[str, str, str], set[str]] = {}
    for result in element.findall("result"):
        counts_of_run = {k: int(v) for k, v in result.attrib.items() if k != "spec"}
        run = counts_of_run["pass"] + counts_of_run["fail"] + counts_of_run["error"] + counts_of_run["wrong-error"]
        if best is None or run > best[0]:
            best = (run, counts_of_run)
        spec = result.get("spec")
        suite = "xslt40" if spec == "XT40" else "qt4"
        implementation_failures += counts_of_run["fail"] + counts_of_run["error"]
        for failure in result.findall("failure"):
            case, outcome = failure.get("case"), failure.get("outcome")
            reason = discrepancies.get((suite, test_set, case, outcome, failure.get("fingerprint")))
            if reason:
                implementation_failures -= 1
                explained.setdefault((case, outcome, reason), set()).add(spec)
    evidence = best[1] if best else dict.fromkeys(COUNT_KEYS, 0)
    evidence["implementation_failures"] = implementation_failures
    evidence["discrepancies"] = [
        {"test-set": test_set, "case": case, "outcome": outcome,
         "specs": " ".join(sorted(specs)), "reason": reason}
        for (case, outcome, reason), specs in sorted(explained.items())
    ]
    return evidence


def load_evidence() -> list[dict]:
    """Each test set (and each function's part of the EXPath File set):
    its name, suite, the spec anchors it links to, and its counts."""
    path = DATA / "qt4.xml"
    records = []
    if not path.exists():
        return records
    root = ET.parse(path).getroot()
    ledger = ET.parse(DATA / "qt4-discrepancies.xml").getroot()
    suite_pins = {"qt4": "suite-commit", "xslt40": "xslt-suite-commit"}
    specifications_commit = (ROOT / "third_party/qtspecs.commit").read_text().strip()
    active_suites = set()
    for suite, filename in (("qt4", "qt4tests.commit"), ("xslt40", "xslt40-test.commit")):
        pin = (ROOT / "third_party" / filename).read_text().strip()
        if pin == root.get(suite_pins[suite]) == ledger.get(suite_pins[suite]):
            active_suites.add(suite)
    discrepancies = {}
    for entry in ledger.findall("case"):
        key = tuple(entry.get(attribute) for attribute in ("suite", "test-set", "name", "outcome", "fingerprint"))
        if (key in discrepancies or None in key or key[0] not in ("qt4", "xslt40")
                or key[3] not in ("fail", "error") or not re.fullmatch(r"[a-f0-9]{64}", key[4])
                or not (entry.text or "").strip()):
            raise ReferenceError(f"Invalid or duplicate QT4 discrepancy {key}")
        if (ledger.get("specifications-commit") == specifications_commit
                and key[0] in active_suites):
            discrepancies[key] = entry.text.strip()
    for test_set in root.findall("test-set"):
        record = {
            "name": test_set.get("name"),
            "suite": test_set.get("suite", "qt4"),
            "file": test_set.get("file", ""),
            "links": test_set.get("links").split(),
        }
        record.update(test_set_evidence(test_set, record["name"], discrepancies))
        records.append(record)
        for part in test_set.findall("part"):
            part_record = {"name": f"{test_set.get('name')} ({part.get('function')})", "suite": "qt4", "links": [], "function": part.get("function")}
            part_record.update(test_set_evidence(part, record["name"], discrepancies))
            records.append(part_record)
    return records


def evidence_runs() -> list[dict]:
    path = DATA / "qt4.xml"
    if not path.exists():
        return []
    return [dict(run.attrib) for run in ET.parse(path).getroot().findall("run")]


# ----------------------------------------------------------- Examples


def xquery_string(text: str) -> str:
    return '"' + text.replace("&", "&amp;").replace('"', '""') + '"'


# Error namespaces whose errors say an example needs what this run does
# not give it (files, a decimal format, a document it names): the example
# is then not run, rather than failed.
ENVIRONMENT_ERRORS = {
    ("http://www.w3.org/2005/xqt-errors", "FODF1280"),
    ("http://www.w3.org/2005/xqt-errors", "FODC0002"),
    ("http://www.w3.org/2005/xqt-errors", "FOUT1170"),
    ("http://www.w3.org/2005/xqt-errors", "FODC0004"),
}
ENVIRONMENT_NAMESPACES = {"http://expath.org/ns/file"}


def split_prolog(expression: str) -> tuple[list[str], str]:
    """An example may start with prolog declarations ("declare namespace
    p = ...;"): they go to the query's prolog."""
    prolog = []
    rest = expression.lstrip()
    while rest.startswith("declare "):
        end = rest.find(";")
        if end < 0:
            break
        prolog.append(rest[: end + 1])
        rest = rest[end + 1 :].lstrip()
    return prolog, rest


def expected_expression(text: str, *, normalizes_whitespace: bool = False) -> str:
    """The catalogs write some results as words (true, false), and a
    sequence of nodes as the nodes one after another, with no commas."""
    stripped = text.strip()
    if stripped in ("true", "false"):
        return stripped + "()"
    if normalizes_whitespace and stripped.startswith("<"):
        # The catalog prints indentation between elements. Read the
        # result as XML so spaces without line breaks remain content.
        pattern = r">[ \t]*[\r\n][ \t\r\n]*<"
        return f"parse-xml(replace({xquery_string(stripped)}, '{pattern}', '><'))/*"
    if stripped.startswith("<"):
        try:
            wrapper = ET.fromstring(f"<wrapper>{stripped}</wrapper>")
        except ET.ParseError:
            return text
        children = list(wrapper)
        if len(children) > 1 and not (wrapper.text or "").strip() and all(not (c.tail or "").strip() for c in children):
            pieces = []
            rest = stripped
            depth = 0
            start = 0
            # Split the text at the ends of the top-level elements.
            for match in re.finditer(r"<(/?)[^>]*?(/?)>", rest):
                closing, empty = match.group(1), match.group(2)
                if match.group(0).startswith(("<?", "<!")):
                    continue
                if closing:
                    depth -= 1
                elif not empty:
                    depth += 1
                if depth == 0:
                    pieces.append(rest[start : match.end()].strip())
                    start = match.end()
            if len(pieces) == len(children):
                return ",\n".join(pieces)
    return text


def build_query(expression: str, variables, expected, error_code, mode: str, *,
                normalizes_whitespace: bool = False) -> str:
    declarations, expression = split_prolog(expression)
    prolog = ['xquery version "4.0";'] + declarations
    prolog.append(
        "declare function local:unwrap($value as item()*) as item()* {"
        " for $item in $value return if ($item instance of document-node()) then $item/node() else $item };"
    )
    for name, value in variables:
        prolog.append(f"declare variable ${name} := (\n{value}\n);")
    body = f"(\n{expression}\n)"
    if mode == "print":
        return "\n".join(prolog[:1] + declarations + [f"declare variable ${name} := (\n{value}\n);" for name, value in variables]) + "\n" + body + "\n"
    error_text = "'ERROR ' || namespace-uri-from-QName($err:code) || ' ' || local-name-from-QName($err:code)"
    if error_code is not None:
        check = (
            "try { let $actual := " + body + " return 'NO-ERROR ' || serialize($actual, { 'method': 'adaptive' }) }"
            " catch * { " + error_text + " }"
        )
    else:
        options = ""
        if normalizes_whitespace and expected.strip().startswith("<"):
            # A serialized example cannot specify type annotations.
            options = ", {'type-variety': false(), 'typed-values': false()}"
        expected = expected_expression(expected, normalizes_whitespace=normalizes_whitespace)
        check = (
            "try { let $actual := " + body + f" let $expected := (\n{expected}\n)"
            f" return if (deep-equal(local:unwrap($actual), local:unwrap($expected){options})) then 'PASS'"
            " else 'FAIL ' || serialize($actual, { 'method': 'adaptive' }) || ' <> ' || serialize($expected, { 'method': 'adaptive' }) }"
            " catch * { " + error_text + " || ' ' || $err:description }"
        )
    return "\n".join(prolog) + "\n" + check + "\n"


class Runner:
    """Runs queries with the sxml program, each in a fresh directory, and
    caches results by the program's and the query's bytes."""

    def __init__(self, jobs: int):
        self.program = sxml_program()
        if not self.program.exists():
            raise ReferenceError(f"{self.program} does not exist: cmake --build --preset release")
        self.program_hash = hashlib.sha256(self.program.read_bytes()).hexdigest()
        self.jobs = jobs
        try:
            self.cache = json.loads(CACHE.read_text())
            if self.cache.get("program") != self.program_hash:
                self.cache = {"program": self.program_hash, "results": {}}
        except (OSError, ValueError):
            self.cache = {"program": self.program_hash, "results": {}}

    def key(self, query: str, context: str | None, method: str) -> str:
        return hashlib.sha256((method + "\0" + query + "\0" + (context or "")).encode()).hexdigest()

    def run_one(self, query: str, context: str | None, method: str) -> dict:
        with tempfile.TemporaryDirectory(prefix="sxml-reference-") as directory:
            query_path = Path(directory) / "example.xq"
            query_path.write_text(query, encoding="utf-8")
            if method == "xslt":
                (Path(directory) / "input.xml").write_text(context or "<input/>", encoding="utf-8")
                query_path.rename(Path(directory) / "stylesheet.xsl")
                command = [str(self.program), "transform", "stylesheet.xsl", "input.xml"]
            else:
                command = [str(self.program), "xquery", "--allow-file-access", f"--method={method}"]
                if context is not None:
                    (Path(directory) / "context.xml").write_text(context, encoding="utf-8")
                    command.append("--context-item=context.xml")
                command.append("example.xq")
            try:
                completed = subprocess.run(command, cwd=directory, capture_output=True, timeout=EXAMPLE_TIMEOUT)
            except subprocess.TimeoutExpired:
                return {"status": 124, "stdout": "", "stderr": "timed out"}
            return {
                "status": completed.returncode,
                "stdout": completed.stdout.decode("utf-8", "replace"),
                "stderr": completed.stderr.decode("utf-8", "replace"),
            }

    def run(self, jobs: list[tuple]) -> list[dict]:
        """jobs: (query, context document or None[, method]); the method is
        text (a check) unless given (adaptive: what sxml prints)."""
        results: list[dict | None] = [None] * len(jobs)
        pending = []
        for index, job in enumerate(jobs):
            query, context = job[0], job[1]
            method = job[2] if len(job) > 2 else "text"
            key = self.key(query, context, method)
            if key in self.cache["results"]:
                results[index] = self.cache["results"][key]
            else:
                pending.append((index, key, query, context, method))
        with concurrent.futures.ThreadPoolExecutor(max_workers=self.jobs) as pool:
            futures = {pool.submit(self.run_one, query, context, method): (index, key) for index, key, query, context, method in pending}
            for future in concurrent.futures.as_completed(futures):
                index, key = futures[future]
                result = future.result()
                results[index] = result
                self.cache["results"][key] = result
        return results  # type: ignore[return-value]

    def save(self):
        # Several checks may run at once (one per author): merge with what
        # is there and replace the file in one rename.
        CACHE.parent.mkdir(parents=True, exist_ok=True)
        try:
            current = json.loads(CACHE.read_text())
            if current.get("program") == self.program_hash:
                current["results"].update(self.cache["results"])
                self.cache = current
        except (OSError, ValueError):
            pass
        temporary = CACHE.with_name(f"{CACHE.name}.{os.getpid()}")
        temporary.write_text(json.dumps(self.cache))
        temporary.replace(CACHE)


def verdict(check: dict, error_code: str | None) -> tuple[str, str]:
    output = check["stdout"].strip()
    if check["status"] != 0 and error_code is not None and re.search(
        rf"\berr:{re.escape(error_code.split(':')[-1])}\b", check["stderr"]
    ):
        # A static error (in the prolog, say) is raised before try/catch runs.
        return "pass", ""
    if check["status"] != 0:
        detail = check["stderr"].strip().splitlines()
        return "error", (detail[0] if detail else f"exit {check['status']}")
    if output.startswith("ERROR "):
        words = output.split(" ", 3)
        namespace = words[1] if len(words) > 1 else ""
        local = words[2] if len(words) > 2 else ""
        if error_code is not None and local == error_code.split(":")[-1]:
            return "pass", ""
        if (namespace, local) in ENVIRONMENT_ERRORS or namespace in ENVIRONMENT_NAMESPACES:
            return "not-run", f"needs what the example assumes: {output[6:]}"
        return "error" if error_code is None else "fail", output
    if output == "PASS" and error_code is None:
        return "pass", ""
    return "fail", output


def normalize_output(text: str) -> str:
    text = re.sub(r"^<\?xml[^>]*\?>", "", text.strip())
    return " ".join(text.split())


def transform_verdict(run: dict, example: dict) -> tuple[str, str]:
    """A stylesheet example: its output, whitespace collapsed, must be the
    expected output; or it must fail with the expected error."""
    if example["error_code"] is not None:
        code = re.escape(example["error_code"])
        if run["status"] != 0 and re.search(rf"(err:|Q\{{http://www\.w3\.org/2005/xqt-errors\}}){code}\b", run["stderr"]):
            return "pass", ""
        return "fail", (run["stderr"].strip() or run["stdout"].strip())[:400]
    if run["status"] != 0:
        detail = run["stderr"].strip().splitlines()
        return "error", (detail[0] if detail else f"exit {run['status']}")
    if normalize_output(run["stdout"]) == normalize_output(example["expected"]):
        return "pass", ""
    return "fail", normalize_output(run["stdout"])[:400]


# ----------------------------------------------------------- The join


def join(functions: dict[str, Function], rows: list[dict], entries: dict[str, dict]) -> list[str]:
    problems = []
    for row in rows:
        prefix = PREFIX_OF.get(row["namespace"])
        if prefix is None:
            problems.append(f"registry: {{{row['namespace']}}}{row['local']} is in a namespace the reference has no prefix for (NAMESPACES in tools/reference/build.py)")
            continue
        function_id = f"{prefix}:{row['local']}"
        if function_id not in functions:
            functions[function_id] = Function(id=function_id, prefix=prefix, local=row["local"], namespace=row["namespace"], spec=None)
        functions[function_id].rows.append(row)
    for function_id, entry in entries.items():
        if function_id not in functions:
            problems.append(f"{entry['path'].relative_to(ROOT)}: no specification and no registered function has this name")
            continue
        functions[function_id].entry = entry
    for function in functions.values():
        if function.spec is None:
            if function.entry is None:
                problems.append(f"{function.id}: sxml registers it, no specification defines it, and it has no entry (write {entry_path(function.id).relative_to(ROOT)} with <extension>)")
            elif function.entry["extension"] is None:
                problems.append(f"{entry_path(function.id).relative_to(ROOT)}: {function.id} is an sxml extension: the entry needs <extension title=... url=...>")
            if not function.signatures:
                function.signatures = [Signature(parameters=list(r["parameters"]), result=r["result"]) for r in function.rows]
    return problems


# Parameters an XSLT caller never writes: the current item and the
# variables an enclosing instruction sets (fn:current, fn:regex-group).
IMPLICIT_DEFAULTS = {"current-item", "context-variable"}


def visible_parameters(row: dict) -> list[Parameter]:
    return [p for p in row["parameters"] if p.default not in IMPLICIT_DEFAULTS]


def compare_signatures(function: Function):
    """Differences between the spec's signatures and the registry's rows.
    function.differences change the status (arities, parameter names, which
    keyword arguments use); function.type_notes do not (a declared type
    that differs is only visible through the tests, which count)."""
    function.type_notes = []
    if function.spec is None or not function.rows:
        return
    spec_arities = set()
    for signature in function.signatures:
        spec_arities.update(range(signature.minimum, signature.maximum + 1))
    sxml_arities = set()
    variadic = False
    for row in function.rows:
        parameters = visible_parameters(row)
        required = sum(1 for p in parameters if p.required)
        sxml_arities.update(range(required, len(parameters) + 1))
        variadic = variadic or row["variadic"]
    if not variadic and spec_arities != sxml_arities:
        function.differences.append(
            f"arities: the specification has {format_arities(spec_arities)}, sxml {format_arities(sxml_arities)}"
        )
    if len(function.signatures) == 1 and len(function.rows) == 1:
        spec_signature = function.signatures[0]
        row = function.rows[0]
        for spec_parameter, row_parameter in zip(spec_signature.parameters, visible_parameters(row)):
            if spec_parameter.name != row_parameter.name:
                function.differences.append(f"parameter ${spec_parameter.name} is ${row_parameter.name} in sxml")
            elif normalize_type(spec_parameter.type) != normalize_type(row_parameter.type):
                function.type_notes.append(
                    f"parameter ${spec_parameter.name}: the specification declares {spec_parameter.type}, sxml {row_parameter.type}"
                )
        if normalize_type(spec_signature.result) != normalize_type(row["result"]):
            function.type_notes.append(f"result: the specification declares {spec_signature.result}, sxml {row['result']}")


def normalize_type(text: str) -> str:
    """Types compared as text, with what does not change the type removed:
    whitespace, the fn: prefix, and the parameter names F&O writes in
    function types (fn($item as item()) is fn(item()))."""
    text = re.sub(r"\$[\w.-]+\s+as\s+", "", text)
    return re.sub(r"\s+", "", text).replace("fn:", "")


def format_arities(arities: set[int]) -> str:
    return ", ".join(str(a) for a in sorted(arities)) or "none"


def implemented(function: Function) -> bool:
    """Registered, found by function-lookup or function-available, or
    passing tests of its own test set (fn:apply-templates, which sxml
    serves while function-available reports it false)."""
    tests = function.evidence.get("tests") or {}
    return bool(function.rows) or bool(function.evidence.get("lookup")) or tests.get("pass", 0) > 0


def status_of(function: Function) -> str:
    if not implemented(function):
        return "missing"
    failing_examples = sum(1 for r in function.example_results if r["verdict"] in ("fail", "error"))
    if function.evidence["implementation_failures"] or failing_examples or function.differences:
        return "partial"
    return "complete"


# --------------------------------------------------------- Generation


def run_examples(functions: dict[str, Function], runner: Runner, only: set[str] | None):
    jobs = []
    owners = []
    for function in functions.values():
        if only and function.id not in only:
            continue
        for index, example in enumerate(function.spec_examples):
            if not example.runnable:
                continue
            jobs.append((build_query(example.expression, example.variables, example.expected,
                                     example.error_code, "check",
                                     normalizes_whitespace=example.normalizes_whitespace), None))
            owners.append((function, "spec", index))
        if function.entry:
            for index, example in enumerate(function.entry["examples"]):
                if example["stylesheet"]:
                    jobs.append((example["stylesheet"] + "\n", example["context"], "xslt"))
                    owners.append((function, "entry-transform", index))
                    continue
                jobs.append((build_query(example["expression"], example["variables"], example["expected"], example["error_code"], "check"), example["context"]))
                owners.append((function, "entry-check", index))
                jobs.append((build_query(example["expression"], example["variables"], None, None, "print"), example["context"], "adaptive"))
                owners.append((function, "entry-print", index))
    results = runner.run(jobs)
    for function in functions.values():
        function.example_results = [
            {"verdict": "not-run", "detail": e.reason} if not e.runnable else None for e in function.spec_examples
        ]
        if function.entry:
            function.entry_results = [{} for _ in function.entry["examples"]]
    for (function, kind, index), result in zip(owners, results):
        if kind == "spec":
            example = function.spec_examples[index]
            state, detail = verdict(result, example.error_code)
            function.example_results[index] = {"verdict": state, "detail": detail}
        elif kind == "entry-transform":
            example = function.entry["examples"][index]
            state, detail = transform_verdict(result, example)
            function.entry_results[index] = {
                "verdict": state,
                "detail": detail,
                "output": re.sub(r"^<\?xml[^>]*\?>\n?", "", result["stdout"]).rstrip("\n"),
                "stderr": result["stderr"].strip(),
            }
        elif kind == "entry-check":
            example = function.entry["examples"][index]
            state, detail = verdict(result, example["error_code"])
            function.entry_results[index]["verdict"] = state
            function.entry_results[index]["detail"] = detail
        else:
            function.entry_results[index]["output"] = result["stdout"].rstrip("\n")
            function.entry_results[index]["stderr"] = result["stderr"].strip()


def lookup_missing(functions: dict[str, Function], runner: Runner):
    """A spec function with no registry row may still be served (by the
    compiler, as fn:concat's variadic form or fn:function-lookup is):
    ask sxml with function-lookup for each of its arities."""
    jobs = []
    owners = []
    for function in functions.values():
        if function.rows or function.spec is None:
            continue
        arities = set()
        for signature in function.signatures:
            arities.update(range(signature.minimum, signature.maximum + 1))
        if function.spec == "xslt-40":
            # XSLT-only functions the XSLT compiler serves: ask an XSLT
            # stylesheet (XSLT 4.0, fn:function-available).
            tests = ", ".join(f"function-available('Q{{{function.namespace}}}{function.local}', {arity})" for arity in sorted(arities))
            stylesheet = (
                '<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">'
                '<xsl:output method="text"/>'
                f'<xsl:template match="/"><xsl:value-of select="{tests}" separator=" "/></xsl:template>'
                "</xsl:stylesheet>\n"
            )
            jobs.append((stylesheet, None, "xslt"))
            owners.append(function)
            continue
        tests = " , ".join(
            f"exists(function-lookup(QName({xquery_string(function.namespace)}, {xquery_string(function.local)}), {arity}))"
            for arity in sorted(arities)
        ) or "false()"
        query = f'xquery version "4.0";\ntry {{ string-join(({tests}) ! string(.), " ") }} catch * {{ "ERROR " || $err:code }}\n'
        jobs.append((query, None, "text"))
        owners.append(function)
    for function, result in zip(owners, runner.run(jobs)):
        words = result["stdout"].split()
        function.evidence["lookup"] = bool(words) and all(word == "true" for word in words)


def attach_evidence(functions: dict[str, Function], records: list[dict]):
    """The test sets of a function: the one named for it (fn-abs for
    fn:abs, map-merge for map:merge), and those named for no function that
    link to its section (prod-DecimalFormatDecl for fn:format-number). The
    suite's links alone are not enough: fn-tail links to func-head."""
    by_anchor = {f.anchor.rsplit("#", 1)[-1]: f for f in functions.values() if f.spec}
    sets_of: dict[str, list[dict]] = {}
    for record in records:
        if record.get("function"):
            sets_of.setdefault(record["function"], []).append(record)
            continue
        if record["name"] == EXPATH_FILE_SET:
            continue
        if record["suite"] == "xslt40":
            # A set under tests/fn/ is named for its function; one under
            # tests/insn/ for an instruction (xsl:apply-templates, not
            # fn:apply-templates) and counts only through XT40_SETS.
            default = [f"fn:{record['name']}"] if record["file"].startswith("tests/fn/") else []
            targets = XT40_SETS.get(record["name"], default)
            for target in targets:
                if target in functions and functions[target].spec == "xslt-40":
                    sets_of.setdefault(target, []).append(record)
            continue
        prefix, _, local = record["name"].partition("-")
        named = functions.get(f"{prefix}:{local}") if prefix in NAMESPACES else None
        if named is not None:
            sets_of.setdefault(named.id, []).append(record)
            continue
        for link in record["links"]:
            linked = by_anchor.get(link)
            if linked is not None:
                sets_of.setdefault(linked.id, []).append(record)
    for function in functions.values():
        sets = sets_of.get(function.id, [])
        totals = {"pass": 0, "fail": 0, "error": 0, "not-run": 0, "wrong-error": 0}
        for test_set in sets:
            for key in totals:
                totals[key] += test_set.get(key, 0)
        function.evidence["test_sets"] = [s["name"] for s in sets]
        function.evidence["suites"] = sorted({s["suite"] for s in sets})
        function.evidence["tests"] = totals if sets else {}
        function.evidence["implementation_failures"] = sum(s["implementation_failures"] for s in sets)
        function.evidence["discrepancies"] = [
            case for test_set in sets for case in test_set.get("discrepancies", [])
        ]


def signature_text(function: Function, signature: Signature) -> str:
    parameters = []
    for parameter in signature.parameters:
        text = f"${parameter.name} as {parameter.type}"
        if not parameter.required:
            text += f" := {parameter.default or '()'}" if parameter.default and parameter.default not in ("supplied",) else ""
        parameters.append(text)
    if len(", ".join(parameters)) > 60:
        inner = ",\n  ".join(parameters)
        return f"{function.id}(\n  {inner}\n) as {signature.result}"
    return f"{function.id}({', '.join(parameters)}) as {signature.result}"


def counts(functions: list[Function]) -> dict[str, int]:
    return {
        "functions": len(functions),
        "implemented": sum(1 for f in functions if f.status != "missing"),
        "complete": sum(1 for f in functions if f.status == "complete"),
        "partial": sum(1 for f in functions if f.status == "partial"),
        "missing": sum(1 for f in functions if f.status == "missing"),
        "documented": sum(1 for f in functions if f.documented),
    }


def group_key(function: Function) -> str:
    if function.spec is None:
        return "sxml extensions"
    return SPECS[function.spec]["short"]


def make_xml(functions: list[Function], runs: list[dict]) -> str:
    root = ET.Element("reference", xmlns=OUT_NS)
    root.set("specifications-commit", (ROOT / "third_party/qtspecs.commit").read_text().strip())
    for run in runs:
        ET.SubElement(root, "evidence-run", **{k: v for k, v in run.items() if k in ("commit", "date", "spec")})
    totals = ET.SubElement(root, "totals")
    groups: dict[str, list[Function]] = {}
    for function in functions:
        groups.setdefault(group_key(function), []).append(function)
    ET.SubElement(totals, "group", name="all", **{k: str(v) for k, v in counts(functions).items()})
    for name, members in groups.items():
        ET.SubElement(totals, "group", name=name, **{k: str(v) for k, v in counts(members).items()})
    for function in functions:
        element = ET.SubElement(
            root,
            "function",
            id=function.id,
            namespace=function.namespace,
            name=function.local,
            status=function.status,
            documented="true" if function.documented else "false",
        )
        if function.spec:
            element.set("spec", function.spec)
            element.set("anchor", function.anchor)
            if function.sections:
                element.set("section", function.sections[-1][1])
        languages = sorted({language for row in function.rows for language in row["languages"]})
        if languages:
            element.set("languages", " ".join(languages))
        element.set("page", f"/reference/{slug(function.id)}")
        for signature in function.signatures:
            signature_element = ET.SubElement(element, "signature", **{"arity-min": str(signature.minimum), "arity-max": str(signature.maximum)})
            for parameter in signature.parameters:
                attributes = {"name": parameter.name, "type": parameter.type, "required": "true" if parameter.required else "false"}
                if not parameter.required and parameter.default and function.spec:
                    attributes["default"] = parameter.default
                ET.SubElement(signature_element, "parameter", **attributes)
            ET.SubElement(signature_element, "result", type=signature.result)
        implementation = ET.SubElement(element, "implementation", registered="true" if function.rows else "false")
        if function.rows:
            implementation.set("source", " ".join(sorted({row["source"] for row in function.rows})))
        elif function.evidence.get("lookup"):
            implementation.set("served-by", "compiler")
        elif implemented(function):
            implementation.set("served-by", "compiler (found by its tests only)")
        for difference in function.differences:
            ET.SubElement(implementation, "difference").text = difference
        for note in function.type_notes:
            ET.SubElement(implementation, "type-note").text = note
        tests = function.evidence.get("tests")
        if tests:
            test_element = ET.SubElement(
                element,
                "tests",
                suite=" ".join(function.evidence["suites"]),
                **{"test-sets": " ".join(function.evidence["test_sets"])},
                passed=str(tests["pass"]),
                failed=str(tests["fail"]),
                errors=str(tests["error"]),
                **{"not-run": str(tests["not-run"])},
            )
            if tests["wrong-error"]:
                test_element.set("wrong-errors", str(tests["wrong-error"]))
            for case in function.evidence["discrepancies"]:
                attributes = {key: value for key, value in case.items() if key != "reason"}
                ET.SubElement(test_element, "discrepancy", attributes).text = case["reason"]
        if function.spec_examples:
            results = function.example_results
            ET.SubElement(
                element,
                "spec-examples",
                total=str(len(results)),
                passed=str(sum(1 for r in results if r["verdict"] == "pass")),
                failed=str(sum(1 for r in results if r["verdict"] in ("fail", "error"))),
                **{"not-run": str(sum(1 for r in results if r["verdict"] == "not-run"))},
            )
        if function.entry:
            ET.SubElement(element, "summary").text = function.entry["summary"]
            for example, result in zip(function.entry["examples"], function.entry_results):
                example_element = ET.SubElement(element, "example", verdict=result.get("verdict", ""))
                if example["deviation"] is not None:
                    example_element.set("deviation", example["deviation"])
                if example["stylesheet"]:
                    ET.SubElement(example_element, "stylesheet").text = example["stylesheet"]
                else:
                    ET.SubElement(example_element, "expression").text = example["expression"]
                if example["error_code"]:
                    ET.SubElement(example_element, "error", code=example["error_code"])
                else:
                    ET.SubElement(example_element, "output").text = result.get("output", "")
        elif function.spec_summary:
            ET.SubElement(element, "spec-summary").text = function.spec_summary
    ET.indent(root)
    return '<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


STATUS_LABEL = {"complete": "Complete", "partial": "Partial", "missing": "Not implemented"}


def badge(function: Function) -> str:
    return f'<span class="ref-badge ref-{function.status}">{STATUS_LABEL[function.status]}</span>'


def code_block(text: str, language: str = "xquery") -> str:
    fence = "```"
    while fence in text:
        fence += "`"
    return f"{fence}{language}\n{text}\n{fence}"


def make_page(function: Function, by_id: dict[str, Function]) -> str:
    lines = ["---", f"title: {function.id}", "outline: [2, 3]", "---", "", f"# {function.id}", ""]
    meta = [badge(function)]
    if function.documented:
        pass
    else:
        meta.append('<span class="ref-badge ref-undocumented">Not documented yet</span>')
    lines.append(" ".join(meta))
    lines.append("")
    if function.entry:
        lines.append(markdown_text(function.entry["summary"]))
    elif function.spec_summary:
        lines.append(f"> {markdown_text(function.spec_summary)}")
        lines.append(">")
        lines.append(f"> — the summary in [{SPECS[function.spec]['short']}]({function.anchor})")
    lines.append("")
    facts = []
    if function.spec:
        section = f", {function.sections[-1][1]}" if function.sections else ""
        facts.append(f"**Specification:** [{SPECS[function.spec]['title']}{markdown_text(section)}]({function.anchor})")
    elif function.entry and function.entry["extension"]:
        extension = function.entry["extension"]
        target = f"[{extension['title']}]({extension['url']})" if extension["url"] else extension["title"]
        facts.append(f"**Defined by:** {target} (an sxml extension)")
    facts.append(f"**Namespace:** `{function.namespace}`")
    languages = sorted({language for row in function.rows for language in row["languages"]})
    if languages:
        names = {"xpath": "XPath", "xquery": "XQuery", "xslt": "XSLT"}
        facts.append("**Available in:** " + ", ".join(names[language] for language in languages))
    features = sorted({row["source"].split(":", 1)[1] for row in function.rows if row["source"].startswith("feature:")})
    if "expath-file" in features:
        facts.append("**Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API")
    lines.extend(f"- {fact}" for fact in facts)
    lines.append("")
    lines.append("## Signature")
    lines.append("")
    for signature in function.signatures:
        lines.append(code_block(signature_text(function, signature)))
        lines.append("")
    if function.entry and function.entry["usage"]:
        lines.append("## When to use it")
        lines.append("")
        for paragraph in function.entry["usage"]:
            lines.append(markdown_text(paragraph))
            lines.append("")
    if function.entry:
        lines.append("## Examples")
        lines.append("")
        for example, result in zip(function.entry["examples"], function.entry_results):
            if example["deviation"] is not None:
                continue
            if example["title"]:
                lines.append(f"### {markdown_text(example['title'])}")
                lines.append("")
            if example["context"]:
                lines.append("With this document as the context item:")
                lines.append("")
                lines.append(code_block(example["context"], "xml"))
                lines.append("")
            for name, value in example["variables"]:
                lines.append(f"With `${name}` bound to:")
                lines.append("")
                lines.append(code_block(value))
                lines.append("")
            if example["stylesheet"]:
                lines.append("The stylesheet:")
                lines.append("")
                lines.append(code_block(example["stylesheet"], "xml"))
                lines.append("")
                if example["error_code"]:
                    lines.append(f"`sxml transform` reports `err:{example['error_code']}`.")
                else:
                    lines.append("`sxml transform` prints:")
                    lines.append("")
                    lines.append(code_block(result.get("output", ""), "text"))
                lines.append("")
                continue
            lines.append(code_block(example["expression"]))
            lines.append("")
            if example["error_code"]:
                lines.append(f"raises `err:{example['error_code'].split(':')[-1]}`.")
            else:
                lines.append("sxml prints:")
                lines.append("")
                lines.append(code_block(result.get("output", ""), "text"))
            lines.append("")
    deviations = [
        (example, result)
        for example, result in zip(function.entry["examples"], function.entry_results)
        if example["deviation"] is not None
    ] if function.entry else []
    if deviations:
        lines.append("## Where sxml differs from the specification")
        lines.append("")
        for example, result in deviations:
            lines.append(markdown_text(example["deviation"]))
            lines.append("")
            if example["stylesheet"]:
                lines.append(code_block(example["stylesheet"], "xml"))
            else:
                lines.append(code_block(example["expression"]))
            lines.append("")
            if example["error_code"]:
                lines.append(f"sxml today raises `err:{example['error_code'].split(':')[-1]}`.")
            else:
                lines.append("sxml today prints:")
                lines.append("")
                lines.append(code_block(result.get("output", ""), "text"))
            lines.append("")
    if function.entry and function.entry["notes"]:
        lines.append("## Notes")
        lines.append("")
        for note in function.entry["notes"]:
            lines.append(f"- {markdown_text(note)}")
        lines.append("")
    lines.append("## Conformance")
    lines.append("")
    if not implemented(function):
        lines.append("sxml does not implement this function yet: a call raises `err:XPST0017`.")
        lines.append("")
    tests = function.evidence.get("tests")
    if tests:
        sets = ", ".join(f"`{name}`" for name in function.evidence["test_sets"])
        suite = "W3C XSLT 4.0 test suite" if function.evidence["suites"] == ["xslt40"] else "W3C QT4 test suite"
        wrong_errors = f", {tests['wrong-error']} wrong error codes" if tests["wrong-error"] else ""
        lines.append(
            f"- **{suite}** ({sets}): {tests['pass']} passed, {tests['fail']} failed, "
            f"{tests['error']} errors{wrong_errors}, {tests['not-run']} not run"
        )
    elif function.spec:
        lines.append("- **Test suite:** no test set is named for this function")
    if function.spec_examples:
        results = function.example_results
        passed = sum(1 for r in results if r["verdict"] == "pass")
        failed = [r for r in results if r["verdict"] in ("fail", "error")]
        not_run = sum(1 for r in results if r["verdict"] == "not-run")
        lines.append(f"- **The specification's examples:** {passed} passed, {len(failed)} failed, {not_run} not run here")
    for difference in function.differences:
        lines.append(f"- **Signature differs:** {markdown_text(difference)}")
    for note in function.type_notes:
        lines.append(f"- **Declared type:** {markdown_text(note)}")
    lines.append("")
    if function.evidence["discrepancies"]:
        lines.append("::: details Test suite discrepancies")
        lines.append("")
        for case in function.evidence["discrepancies"]:
            lines.append(
                f"- `{case['test-set']}/{case['case']}` ({case['specs']}, {case['outcome']}). "
                f"{markdown_text(case['reason'])}"
            )
        lines.append("")
        lines.append(":::")
        lines.append("")
    failed_examples = [
        (example, result)
        for example, result in zip(function.spec_examples, function.example_results)
        if result["verdict"] in ("fail", "error")
    ]
    if failed_examples:
        lines.append("::: details The specification's examples that fail")
        for example, result in failed_examples:
            lines.append(code_block(example.expression))
            lines.append("")
            expected = f"err:{example.error_code}" if example.error_code else example.expected
            lines.append("The specification expects:")
            lines.append("")
            lines.append(code_block(expected or "", "text"))
            lines.append("")
            lines.append("sxml gives:")
            lines.append("")
            lines.append(code_block(result["detail"][:600], "text"))
            lines.append("")
        lines.append(":::")
        lines.append("")
    errata = [example for example in function.spec_examples if example.reason.startswith("an erratum")]
    for example in errata:
        lines.append("::: info An example of the specification that is wrong")
        lines.append(code_block(example.expression))
        lines.append("")
        lines.append(markdown_text(example.reason[len("an erratum in the specification: "):]))
        lines.append(":::")
        lines.append("")
    if function.entry and function.entry["see_also"]:
        links = []
        for other in function.entry["see_also"]:
            if other in by_id:
                links.append(f"[{other}](/reference/{slug(other)})")
            else:
                links.append(f"`{other}`")
        lines.append("## See also")
        lines.append("")
        lines.append(", ".join(links))
        lines.append("")
    return "\n".join(lines).rstrip() + "\n"


def progress_bar(part: int, whole: int) -> str:
    percent = 0 if whole == 0 else round(100 * part / whole)
    return f'<span class="ref-bar"><span style="width: {percent}%"></span></span> {part} / {whole} ({percent} %)'


LANGUAGE_GUIDES = [
    ("XPath", "/reference/xpath"),
    ("XPath language reference", "/reference/xpath-reference/"),
    ("XQuery", "/reference/xquery"),
    ("XSLT", "/reference/xslt"),
    ("XSLT language reference", "/reference/xslt-reference/"),
    ("XSD", "/reference/xsd"),
]


def make_index(functions: list[Function], runs: list[dict], history: list[dict]) -> str:
    groups: dict[str, list[Function]] = {}
    for function in functions:
        groups.setdefault(group_key(function), []).append(function)
    total = counts(functions)
    lines = [
        "---",
        "title: Function reference",
        "outline: [2, 2]",
        "---",
        "",
        "# Function reference",
        "",
        "Every function sxml implements or that a specification it follows defines, one page each: the signature, "
        "a short summary for developers, examples whose output is what sxml prints, and the evidence that the "
        "implementation conforms.",
        "",
        "This page is generated (`tools/reference/build.py`) from the specifications' function catalogs, the functions "
        "sxml registers and a run of the W3C QT4 test suite. The same data is machine-readable: "
        "[functions.xml](/reference/functions.xml) ([schema](/reference/functions.xsd)).",
        "",
        "## Language guides and references",
        "",
        "Try a runnable example and look up the syntax you need.",
        "",
        *(f"- [{name}]({link})" for name, link in LANGUAGE_GUIDES),
        "",
        "## Progress",
        "",
        "In the table of contents, a dot's colour is the status: "
        '<span class="ref-dot ref-dot-complete"></span>complete, '
        '<span class="ref-dot ref-dot-partial"></span>partial, '
        '<span class="ref-dot ref-dot-missing"></span>not implemented; '
        'a hollow dot (<span class="ref-dot ref-dot-complete ref-dot-undocumented"></span>) is a function not documented yet.',
        "",
        f"- **Implemented:** {progress_bar(total['implemented'], total['functions'])}",
        f"- **Complete** (matching signature and no implementation failures in the evidence): {progress_bar(total['complete'], total['functions'])}",
        f"- **Documented:** {progress_bar(total['documented'], total['functions'])}",
        "",
        "Status considers every run. Function pages show counts from the broadest run of each test set "
        "and explain each audited discrepancy excluded from the implementation status.",
        "",
        "| Group | Functions | Implemented | Complete | Partial | Not implemented | Documented |",
        "|---|--:|--:|--:|--:|--:|--:|",
    ]
    for name, members in groups.items():
        c = counts(members)
        lines.append(f"| {markdown_text(name)} | {c['functions']} | {c['implemented']} | {c['complete']} | {c['partial']} | {c['missing']} | {c['documented']} |")
    c = total
    lines.append(f"| **All** | **{c['functions']}** | **{c['implemented']}** | **{c['complete']}** | **{c['partial']}** | **{c['missing']}** | **{c['documented']}** |")
    lines.append("")
    if runs:
        described = "; ".join(f"{run.get('spec', '')} at commit `{run.get('commit', '')[:12]}` of {run.get('date', '')}" for run in runs)
        lines.append(f"QT4 evidence: {described}. Specifications: qt4cg/qtspecs at `{(ROOT / 'third_party/qtspecs.commit').read_text().strip()[:12]}`.")
        lines.append("")
    if history:
        lines.append("## History")
        lines.append("")
        lines.append("| Date | Functions | Implemented | Complete | Documented |")
        lines.append("|---|--:|--:|--:|--:|")
        for snapshot in reversed(history[-30:]):
            lines.append(f"| {snapshot['date']} | {snapshot['functions']} | {snapshot['implemented']} | {snapshot['complete']} | {snapshot['documented']} |")
        lines.append("")
    lines.append("## All functions")
    lines.append("")
    for name, members in groups.items():
        lines.append(f"### {markdown_text(name)}")
        lines.append("")
        lines.append("| Function | Status | Documented | Summary |")
        lines.append("|---|---|---|---|")
        for function in members:
            summary = function.entry["summary"] if function.entry else ""
            if len(summary) > 120:
                summary = summary[:117].rsplit(" ", 1)[0] + " …"
            documented = "yes" if function.documented else "—"
            lines.append(f"| [{function.id}](/reference/{slug(function.id)}) | {badge(function)} | {documented} | {markdown_text(summary).replace('|', '&#124;')} |")
        lines.append("")
    return "\n".join(lines).rstrip() + "\n"


STATUS_MARK = {"complete": "ref-dot-complete", "partial": "ref-dot-partial", "missing": "ref-dot-missing"}


def make_sidebar(functions: list[Function]) -> str:
    groups: list[dict] = [{"text": "Reference", "items": [{"text": "Progress and index", "link": "/reference/"}]}]
    groups.append({"text": "Language guides", "items": [
        {"text": name, "link": link} for name, link in LANGUAGE_GUIDES
        if name in ("XQuery", "XSD")
    ]})
    by_section: dict[tuple[str, str], list[Function]] = {}
    order = []
    for function in functions:
        if function.spec:
            key = (SPECS[function.spec]["short"], function.sections[0][1] if function.sections else "Other")
        else:
            key = ("sxml extensions", f"{function.prefix}: {function.namespace}")
        if key not in by_section:
            by_section[key] = []
            order.append(key)
        by_section[key].append(function)
    for key in order:
        spec_short, section = key
        items = []
        for function in by_section[key]:
            documented = "" if function.documented else " ref-dot-undocumented"
            items.append(
                {
                    "text": f'<span class="ref-dot {STATUS_MARK[function.status]}{documented}"></span>{function.id}',
                    "link": f"/reference/{slug(function.id)}",
                }
            )
        groups.append({"text": f"{spec_short}: {section}", "collapsed": True, "items": items})
    return json.dumps(groups, indent=1, ensure_ascii=False) + "\n"


def load_history() -> list[dict]:
    path = DATA / "progress.xml"
    if not path.exists():
        return []
    return [dict(snapshot.attrib) for snapshot in ET.parse(path).getroot().findall("snapshot")]


def make_history(history: list[dict], current: dict[str, int], today: str) -> tuple[list[dict], str]:
    current_text = {k: str(v) for k, v in current.items()}
    last = history[-1] if history else None
    if last is None or {k: last.get(k) for k in current_text} != current_text:
        history = history + [{"date": today, **current_text}]
    root = ET.Element("progress")
    for snapshot in history:
        ET.SubElement(root, "snapshot", **snapshot)
    ET.indent(root)
    return history, '<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


def sort_key(function: Function):
    spec_order = list(SPECS)
    spec_index = spec_order.index(function.spec) if function.spec else len(spec_order)
    return (
        spec_index,
        DOCUMENT_ORDER.get(function.id, len(DOCUMENT_ORDER)),
        PREFIX_ORDER.index(function.prefix) if function.prefix in PREFIX_ORDER else 99,
        function.local,
    )


def assemble(jobs: int, only: set[str] | None = None, today: str | None = None):
    functions = load_spec_functions()
    rows = load_registry()
    entries = load_entries()
    problems = join(functions, rows, entries)
    runner = Runner(jobs)
    lookup_missing(functions, runner)
    attach_evidence(functions, load_evidence())
    run_examples(functions, runner, only)
    runner.save()
    for function in functions.values():
        compare_signatures(function)
        function.status = status_of(function)
        entry_ok = function.entry is not None and all(r.get("verdict") == "pass" for r in function.entry_results)
        function.documented = entry_ok
        if function.entry:
            for example, result in zip(function.entry["examples"], function.entry_results):
                if result.get("verdict") != "pass" and example["deviation"] is not None:
                    problems.append(
                        f"{entry_path(function.id).relative_to(ROOT)}: sxml no longer behaves as the <deviation> "
                        f"`{(example['expression'] or example['stylesheet'])[:80]}` says ({result.get('detail', '')[:200]}): "
                        "if sxml now follows the specification, remove the deviation (and any note about it)"
                    )
                elif result.get("verdict") != "pass":
                    problems.append(
                        f"{entry_path(function.id).relative_to(ROOT)}: the example `{(example['expression'] or example['stylesheet'])[:80]}` "
                        f"{result.get('verdict')}: {result.get('detail', '')[:400]}"
                    )
            for other in function.entry["see_also"]:
                if other not in functions:
                    problems.append(f"{entry_path(function.id).relative_to(ROOT)}: <see-also> names {other}, which the reference does not have")
    ordered = sorted(functions.values(), key=sort_key)
    runs = evidence_runs()
    total = counts(ordered)
    history, history_text = make_history(load_history(), total, today or datetime.date.today().isoformat())
    outputs = {
        PUBLIC / "functions.xml": make_xml(ordered, runs),
        REFERENCE / "index.md": make_index(ordered, runs, history),
        REFERENCE / "sidebar.json": make_sidebar(ordered),
        DATA / "progress.xml": history_text,
    }
    by_id = {f.id: f for f in ordered}
    for function in ordered:
        outputs[REFERENCE / f"{slug(function.id)}.md"] = make_page(function, by_id)
    return ordered, outputs, problems


def generated_pages() -> set[Path]:
    return {p for prefix in NAMESPACES for p in (REFERENCE / prefix).glob("*.md")}


def validate_entries() -> list[str]:
    """Every entry against website/reference/source/entry.xsd, with sxml."""
    paths = sorted(SOURCE.glob("*/*.xml"))
    if not paths:
        return []
    completed = subprocess.run(
        [str(sxml_program()), "validate", f"--schema={SOURCE / 'entry.xsd'}", *[str(p) for p in paths]], capture_output=True
    )
    if completed.returncode != 0:
        return ["entries not valid against website/reference/source/entry.xsd:\n" + completed.stderr.decode()[:4000]]
    return []


def validate_xml(text: str) -> list[str]:
    program = sxml_program()
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "functions.xml"
        path.write_text(text, encoding="utf-8")
        completed = subprocess.run(
            [str(program), "validate", f"--schema={PUBLIC / 'functions.xsd'}", str(path)], capture_output=True
        )
        if completed.returncode != 0:
            return ["functions.xml is not valid against functions.xsd:\n" + completed.stderr.decode()[:3000]]
    return []


def command_build(arguments):
    ordered, outputs, problems = assemble(arguments.jobs)
    problems += validate_xml(outputs[PUBLIC / "functions.xml"]) + validate_entries()
    stale = generated_pages() - set(outputs)
    for path in stale:
        path.unlink()
    for path, text in outputs.items():
        path.parent.mkdir(parents=True, exist_ok=True)
        if not path.exists() or path.read_text(encoding="utf-8") != text:
            path.write_text(text, encoding="utf-8")
    report(ordered, problems)
    return 1 if problems else 0


def command_check(arguments):
    history = load_history()
    today = history[-1]["date"] if history else None
    ordered, outputs, problems = assemble(arguments.jobs, today=today)
    problems += validate_xml(outputs[PUBLIC / "functions.xml"]) + validate_entries()
    for path, text in outputs.items():
        if not path.exists() or path.read_text(encoding="utf-8") != text:
            problems.append(f"{path.relative_to(ROOT)} is not what build.py writes: run tools/reference/build.py build")
    for path in generated_pages() - set(outputs):
        problems.append(f"{path.relative_to(ROOT)} is generated for no function: run tools/reference/build.py build")
    if arguments.complete:
        for function in ordered:
            if not function.documented:
                problems.append(f"{function.id}: no passing entry ({entry_path(function.id).relative_to(ROOT)})")
    report(ordered, problems)
    return 1 if problems else 0


def command_entry(arguments):
    functions = load_spec_functions()
    rows = load_registry()
    function_id = arguments.name
    path = entry_path(function_id)
    entry = load_entry(path)
    entries = {function_id: entry}
    completed = subprocess.run(
        [str(sxml_program()), "validate", f"--schema={SOURCE / 'entry.xsd'}", str(path)], capture_output=True
    )
    schema_problems = [completed.stderr.decode().strip()] if completed.returncode != 0 else []
    problems = [p for p in join(functions, rows, entries) if function_id in p] + schema_problems
    function = functions[function_id]
    runner = Runner(arguments.jobs)
    run_examples(functions, runner, {function_id})
    runner.save()
    for example, result in zip(entry["examples"], function.entry_results):
        print("expression:", example["expression"] or example["stylesheet"])
        print("sxml prints:", result.get("output", ""))
        if result.get("stderr"):
            print("stderr:", result["stderr"])
        print("verdict:", result.get("verdict"), result.get("detail", ""))
        print()
        if result.get("verdict") != "pass":
            problems.append(f"example failed: {(example['expression'] or example['stylesheet'])[:80]}")
    for other in entry["see_also"]:
        if other not in functions:
            problems.append(f"<see-also> names {other}, which the reference does not have")
    if function.spec:
        print("spec summary (do not copy):", function.spec_summary)
    for problem in problems:
        print("PROBLEM:", problem)
    return 1 if problems else 0


def command_evidence(arguments):
    directories = [Path(d) for d in (arguments.xp, arguments.xq, arguments.xt) if d and Path(d).exists()]
    if not directories:
        raise ReferenceError("no QT4 run found: tools/run-qt4.sh --program build/release/tests/qt4/driver/sxml-qt4")
    root = summarize_runs(directories)
    DATA.mkdir(parents=True, exist_ok=True)
    (DATA / "qt4.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n")
    print(f"wrote {(DATA / 'qt4.xml').relative_to(ROOT)}")
    return 0


def report(ordered: list[Function], problems: list[str]):
    total = counts(ordered)
    print(
        f"{total['functions']} functions: {total['implemented']} implemented, {total['complete']} complete, "
        f"{total['partial']} partial, {total['missing']} not implemented; {total['documented']} documented"
    )
    for problem in problems:
        print("PROBLEM:", problem, file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("build")
    check = commands.add_parser("check")
    check.add_argument("--complete", action="store_true")
    entry = commands.add_parser("entry")
    entry.add_argument("name")
    evidence = commands.add_parser("evidence")
    evidence.add_argument("--xp", default=str(ROOT / "build/qt4-run"))
    evidence.add_argument("--xq", default=str(ROOT / "build/qt4-run-xq"))
    evidence.add_argument("--xt", default=str(ROOT / "build/xt-run"))
    arguments = parser.parse_args()
    try:
        return {"build": command_build, "check": command_check, "entry": command_entry, "evidence": command_evidence}[arguments.command](arguments)
    except ReferenceError as error:
        print(f"build.py: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
