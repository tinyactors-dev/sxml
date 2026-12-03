"""Exercise the XML authoring boundary, including the optional text WIT entry."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
SXML = os.getenv("SXML", "sxml")


def invoke(*args, expect=None):
    proc = subprocess.run(args, text=True, capture_output=True)
    if expect is None:
        assert proc.returncode == 0, proc.stderr
    else:
        assert proc.returncode != 0 and expect in proc.stderr, (expect,proc.stderr)
    return proc.stdout


def imported(path):
    return invoke(SXML, "xquery", "--param=grammar=" + str(ROOT/"wit/interface.ixml"),
                  "--param=source=" + str(path), ROOT/"parse-ixml.xq")


def verify(tmp):
    # Copy only documents an application author supplies.
    app = tmp/"app"
    for src in (ROOT/"dwarf").rglob("*"):
        if src.suffix in {".xml", ".xsd", ".xsl"}:
            dest = app / src.relative_to(ROOT/"dwarf")
            dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(src,dest)
    out = tmp/"xml"
    def build(dest, expect=None):
        invoke(ROOT/"compile", app, "--out", dest, "--target", "native", expect=expect)
    build(out)
    # Assert each rejection happens in sxml validation, before native code generation.
    def invalid(file, old, new, diagnostic):
        original = file.read_text()
        assert old in original
        file.write_text(original.replace(old,new,1))
        build(tmp/"invalid", diagnostic)
        file.write_text(original)
    invalid(app/"tables/forms.xml",'code="0x03"','code="0x01"',"uniqueCode")
    invalid(app/"tables/forms.xml",' section="strings"','',"cvc-assertion")
    invalid(app/"interface.xml",'<type name="list">','<type name="u32">',"cvc-assertion")
    invalid(app/"reader.xml",'state="entry"','state="missing"',"gotoTarget")
    invalid(app/"binding.xml",'<field name="offset" from="unit_start"/>','',"event-fields")

    original = ROOT/"tests/dwarf/original.wit"
    xml = ET.canonicalize(from_file=app/"interface.xml", strip_text=True)
    assert ET.canonicalize(imported(original), strip_text=True) == xml
    wit = tmp/"serialized.wit"
    wit.write_text(invoke(SXML,"transform",ROOT/"wit/serialize.xsl",app/"interface.xml"))
    assert ET.canonicalize(imported(wit),strip_text=True) == xml

    # Exercise the actual manifest entry. The text contract replaces interface.xml.
    (app/"interface.xml").unlink()
    shutil.copyfile(original,app/"contract.wit")
    manifest = ET.parse(app/"package.xml")
    root = manifest.getroot()
    for node in root.iter():
        if node.get("source") == "interface.xml":
            node.set("source","$build/contract.xml")
    root.insert(0,ET.Element("ixml",source="contract.wit",grammar="$toolkit/wit/interface.ixml",output="contract.xml"))
    manifest.write(app/"package.xml")
    build(tmp/"text")
    assert (out/"dwarf.h").read_bytes() == (tmp/"text/dwarf.h").read_bytes()
    (app/"contract.wit").write_text("package broken {")
    failure = subprocess.run([ROOT/"compile",app,"--out",tmp/"invalid","--target","native"],
                             capture_output=True,text=True)
    assert failure.returncode and "parse-ixml.xq" in failure.stderr and "Generating" not in failure.stderr
    print("XML-only package built; five invalid edits rejected; WIT/ XML round trip and native headers matched.")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        verify(Path(work))
