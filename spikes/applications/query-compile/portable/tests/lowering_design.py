"""Audit the proposed routes against the selected SXML checkout and vendored catalog."""
from collections import Counter
from pathlib import Path
import re
from xml.etree import ElementTree as ET

portable = Path(__file__).resolve().parents[1]
sxml = portable.parents[3]

def enum_names(header, enum_type, prefix):
    text = (sxml / "src" / header).read_text()
    body = text.split(f"typedef enum {enum_type} {{", 1)[1].split(f"}} {enum_type};", 1)[0]
    return set(re.findall(rf"^\s*{prefix}(\w+)\b", body, re.MULTILINE)) - {"NONE", "COUNT"}

def check():
    catalog = ET.parse(sxml / "third_party/qtspecs/xslt-40-element-catalog.xml")
    elements = {n.attrib["name"] for n in catalog.findall(".//{*}element-syntax")}
    stylesheet_ast = enum_names("xslt_ast_internal.h", "sxml_xslt_ast_kind", "SXML_XSLT_AST_KIND_")
    domains = {
        "query-ast": enum_names("xpath_ast_internal.h", "sxml_ast_kind", "SXML_AST_KIND_"),
        "stylesheet": elements | {k.lower().replace("_", "-") for k in stylesheet_ast},
        "semantic-ir": enum_names("ir_internal.h", "sxml_ir_expression_kind", "SXML_IR_EXPRESSION_KIND_"),
    }
    design = ET.parse(portable / "lowering-design.xml")
    assert Counter(n.attrib["name"] for n in design.findall("domain")) == Counter(domains.keys())
    for name, expected in domains.items():
        rules = design.findall(f"domain[@name='{name}']/rule")
        assert all((rule.text or "").strip() for rule in rules)
        actual = Counter(key for rule in rules for key in rule.attrib["constructs"].split())
        wanted = Counter(expected)
        assert actual == wanted, (name, "missing", wanted - actual, "extra", actual - wanted)
        print(f"{name}: {len(actual)} entries assigned exactly once")

if __name__ == "__main__":
    check()
