"""Generate WIT glue for the paged sections / reader.next cursor ABI profile."""
from pathlib import Path
import re
import shutil
import xml.etree.ElementTree as ET

from cursor_machine import ident

SHARED = Path(__file__).resolve().parent / "binary"


def emit(stage, world, machines):
    if not machines:
        return []
    if len(machines) != 1:
        raise ValueError("cursor profile expects one reader per world")
    plan_path, include, projection_path = machines[0]
    plan = ET.parse(plan_path).getroot()
    projection = ET.parse(projection_path).getroot()
    header = (stage / (world + ".h")).read_text()
    api, = re.findall(r'bool (exports_\w+)_method_reader_next\(', header)
    sections, = re.findall(r'extern void (\w+)_read_at\(', header)
    checks = []

    def check_members(group, local, wit):
        for name in plan.attrib[group].split():
            value = ident(name).upper()
            checks.append(f'_Static_assert({local}_{value} == {wit}_{value}, "WIT {group} mismatch");')

    check_members("reasons", "WHY", api.upper()+"_REASON")
    check_members("parts", "PART", sections.upper()+"_SECTION")
    check_members("events", "EVENT", api.upper()+"_EVENT")
    registers = {x.attrib["name"] for x in plan.iter("set")} | {x.attrib["into"] for x in plan.iter("read")}

    def reg(name):
        if name not in registers:
            raise ValueError("unknown projection register " + name)
        return "m->r_" + ident(name)

    def verify_cases(nodes, expected):
        names = [x.attrib["name"] for x in nodes]
        if len(set(names)) != len(names) or set(names) != set(expected.split()):
            raise ValueError("incomplete or duplicate projection cases")

    def cfield(name):
        return ident(name) + ("_" if name in {"signed", "unsigned"} else "")

    def fields(nodes, dest):
        lines = []
        for field in nodes:
            value = dest + "." + cfield(field.attrib["name"])
            if field.tag == "field":
                lines.append(f"{value} = {reg(field.attrib['from'])};")
            elif field.tag == "variant":
                tag = reg(field.attrib["tag"])
                check_members("kinds", "KIND", api.upper()+"_"+ident(field.attrib["type"]).upper())
                lines.extend([f"{value}.tag = {tag};", f"switch ({tag}) {{"])
                verify_cases(field, plan.attrib["kinds"])
                for case in field:
                    name = case.attrib["name"]
                    child = value + ".val." + cfield(name)
                    lines.append("case KIND_" + ident(name).upper() + ":")
                    if "from" in case.attrib:
                        lines.append(f"    {child} = {reg(case.attrib['from'])};")
                    else:
                        lines.extend("    " + s for s in fields(case, child))
                    lines.append("    break;")
                lines.extend(["default: __builtin_trap();", "}"])
            else:
                raise ValueError("unknown projection " + field.tag)
        return lines

    lines = ["switch (event) {"]
    verify_cases(projection, plan.attrib["events"])
    for event in projection:
        name = ident(event.attrib["name"])
        lines.append("case EVENT_" + name.upper() + ":")
        lines.extend("    " + s for s in fields(event,"out->val.val."+name))
        lines.append("    break;")
    lines.extend(["default: __builtin_trap();", "}"])
    replacements = {"world":world,"api":api,"API":api.upper(),"sections":sections,
                    "machine":include,"checks":"\n".join(checks),"projection":"\n    ".join(lines)}
    template = (SHARED / "resource.c.in").read_text()
    adapter = stage / "cursor-resource.c"
    adapter.write_text(re.sub(r"@(\w+)@", lambda m: replacements[m[1]], template))
    shutil.copyfile(SHARED / "cursor.h", stage / "cursor.h")
    return [adapter]
