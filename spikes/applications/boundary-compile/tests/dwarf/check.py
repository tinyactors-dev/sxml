#!/usr/bin/env python3
"""Build once, compare reference and compiled events, then add a form and rebuild."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET

TEST = Path(__file__).resolve().parent
ROOT = TEST.parent.parent
APP = ROOT / "dwarf"
PARTS = ("info","abbrev","strings","line_strings")


def run(*args, **kwargs):
    return subprocess.check_output(list(map(str, args)), text=True, **kwargs).strip()


def build(app, out):
    run(ROOT/"compile", app, "--out", out)
    run("cc","-Wall","-Wextra","-Werror","-std=c11","-I",out,TEST/"read.c",out/"libdwarf.a","-o",out/"native")
    run("cc","-r","-nostdlib","-Wl,--whole-archive",out/"libdwarf.a","-Wl,--no-whole-archive","-o",out/"linked.o")
    assert set(run("nm","-u",out/"linked.o").split()[1::2]) == {
        "boundary_alloc","boundary_free","examples_debuginfo_sections_read_at","examples_debuginfo_sections_size"}


def unit(dies, *, order="little", wide=False, address=8, table=0):
    width = 8 if wide else 4
    body = (5).to_bytes(2,order) + bytes((1,address)) + table.to_bytes(width,order) + dies
    return (b"\xff"*4 if wide else b"") + len(body).to_bytes(width,order) + body


def decl(code=1, tag=17, children=0, attrs=b""):
    return bytes((code,tag,children)) + attrs + b"\0\0"


def check(tmp, app, out, *, crosscheck=None, info=b"", abbrev=b"", strings=b"", line_strings=b"", order="little",
          expected=None, includes=(), short=False, component=False, sparse=0):
    data = dict(info=info,abbrev=abbrev,strings=strings,line_strings=line_strings)
    for part, buf in data.items():
        (tmp/part).write_bytes(buf)
    case = tmp/"case.json"
    case.write_text(json.dumps({"order":order,"sections":{k:list(v) for k,v in data.items()},
                                "shortRead":short,"stringBase":sparse}))
    native = run(out/"native",order,"short" if short else "full",*(tmp/k for k in PARTS),
                 env={**os.environ,"DWARF_STRING_BASE":str(sparse)})
    js = run("node",TEST/"read.mjs",out/"js/dwarf.js",case)
    assert native == js, ("native / JS",native,js)
    if component:
        wasm = run("node",TEST/"read.mjs",out/"component/dwarf.js",case,"wasm")
        assert wasm == native
    if not short and not sparse:
        ref = run(ROOT/"reference",app,case)
        # Query errors abort evaluation. next() can yield earlier valid events.
        compared = native.splitlines()[-1] if ref.startswith("error ") else native
        assert ref == compared, ("reference / compiled",ref,compared)
    if expected:
        assert native.splitlines()[-1] == expected, (expected,native)
    for pattern in includes:
        assert pattern in native.splitlines(), (pattern,native)
    if crosscheck is not None:
        crosscheck(app, json.loads(case.read_text()), native)
    return native


def suite(tmp,crosscheck=None):
    out = tmp/"build"
    build(APP,out)
    run(os.getenv("JCO","jco"),"transpile",out/"dwarf.wasm","--instantiation","async","--no-wasi-shim",
        "--name","dwarf","-q","-o",out/"component")
    (out/"component/package.json").write_text('{"type":"module"}')
    binary = tmp/"tiny"
    run("gcc","-gdwarf-5","-O0",TEST/"tiny.c","-o",binary)
    raw = {}
    for part, suffix in zip(PARTS,("info","abbrev","str","line_str")):
        run("objcopy","--dump-section",f".debug_{suffix}={tmp/part}",binary,tmp/"copy")
        raw[part] = (tmp/part).read_bytes()
    trace = check(tmp,APP,out,crosscheck=crosscheck,**raw,expected="done",component=True)
    oracle = run("readelf","--debug-dump=info",binary)
    tag_ids = {"DW_TAG_compile_unit":17,"DW_TAG_subprogram":46,"DW_TAG_base_type":36,"DW_TAG_formal_parameter":5}
    oracle_entries = [(int(off,16),int(code),tag_ids[tag]) for off,code,tag in
                      re.findall(r"<[0-9]+><([0-9a-f]+)>: Abbrev Number: (\d+) \((DW_TAG_\w+)\)",oracle)]
    entries = [tuple(map(int,line.split()[1:4])) for line in trace.splitlines() if line.startswith("entry ")]
    assert entries == oracle_entries
    names = []
    for line in trace.splitlines():
        if line.startswith("entry "):
            entry = int(line.split()[3])
        elif line.startswith("attr 3 "):
            _,_,_,kind,part,start,n = line.split()
            assert kind == "6"
            name = raw[PARTS[int(part)]][int(start):int(start)+int(n)].decode()
            names.append((entry,name))
            assert re.search(r'DW_AT_name\s*:.*\b' + re.escape(Path(name).name) + r'$',oracle,re.M), name
    assert (46,"twice") in names and (5,"x") in names
    print("GCC fixture:",len(entries),"DIEs;",sum(s.startswith("attr ") for s in trace.splitlines()),"attributes;",names,flush=True)

    def test(**kwargs):
        return check(tmp, APP, out, crosscheck=crosscheck, **kwargs)

    leaf = decl()+b"\0"
    test(expected="done")
    table = decl(children=1,attrs=bytes([19,33,0x7d,3,8])) + decl(2,5,0,bytes([3,14])) + b"\0"
    dies = b"\1unit\0\2"+(0).to_bytes(4,"little")+b"\0"
    cu = unit(dies)
    test(info=cu+cu,abbrev=table,strings=b"x\0",expected="done",
         includes=("unit 24 48 0 4 8","attr 19 33 1 -3","attr 3 14 6 2 0 1"))
    # Reuse an abbreviation number at another offset with different semantics.
    test(info=unit(b"\1")+unit(b"\1",table=len(leaf)),abbrev=leaf+decl(tag=46)+b"\0",
         includes=("entry 25 1 46 0",),expected="done")
    table = decl(attrs=bytes([17,1,18,7,3,31]))+b"\0"
    for order in ["big","little"]:
        for wide in [False,True]:
            ow = 8 if wide else 4
            dies = b"\1" + (0x1234).to_bytes(4,order) + (2**53+1).to_bytes(8,order) + bytes(ow)
            test(info=unit(dies,order=order,wide=wide,address=4),order=order,abbrev=table,
                 line_strings=b"path\0",expected="done",
                 includes=("attr 17 1 2 4660","attr 18 7 0 9007199254740993","attr 3 31 6 3 0 4"))
    test(info=unit(b"\1"+(2**32).to_bytes(8,"little"),wide=True),abbrev=decl(attrs=bytes([3,14]))+b"\0",
         strings=b"high\0",sparse=2**32,component=True,includes=("attr 3 14 6 2 4294967296 4",),expected="done")
    test(info=unit(b"\1"+b"x"*520+b"\0"),abbrev=decl(attrs=bytes([3,8]))+b"\0",
         includes=("attr 3 8 6 0 13 520",),expected="done")
    test(info=unit(b"\1"+bytes([0xff]*9+[1,0x80,0x7f])),abbrev=decl(attrs=bytes([1,15,2,13]))+b"\0",
         includes=("attr 1 15 0 18446744073709551615","attr 2 13 1 -128"),expected="done")
    # Grow both the runtime declaration vector and its index.
    test(info=unit(b"\x51"),abbrev=b"".join(decl(code=i) for i in range(1,82))+b"\0",expected="done")
    test(info=unit(b"\1"),abbrev=leaf,short=True,expected="error 0 0 host_read")
    invalid = [
        (b"\0\0",leaf,"error 0 2 truncated"),
        (bytes.fromhex("f0ffffff"),leaf,"error 0 0 bad_length"),
        (cu[:-1],leaf,"error 0 0 bad_length"),
        (unit(b"\1",address=3),leaf,"error 0 0 unsupported_unit"),
        (unit(b"\1"),decl()+decl()+b"\0","error 1 5 bad_abbrev"),
        (unit(b"\1"),bytes([1,17,0,0,1]),"error 1 3 bad_abbrev"),
        (unit(b"\3"),leaf,"error 0 12 unknown_code"),
        (unit(b"\1"),decl(attrs=bytes([3,0x77]))+b"\0","error 0 13 unsupported_form"),
        (unit(b"\1"),decl(attrs=bytes([3,8]))+b"\0","error 0 13 unterminated"),
        (unit(b"\1\1"),leaf,"error 0 13 bad_tree"),
        (unit(b"\1"),decl(children=1)+b"\0","error 0 13 bad_tree"),
        (unit(b"\0"),leaf,"error 0 12 bad_tree"),
        (unit(b"\x80")+unit(b"\1"),leaf,"error 0 13 truncated"),
        (unit(b"\x80"*10),leaf,"error 0 12 overflow"),
        (unit(b"\1\x03x"),decl(attrs=bytes([3,24]))+b"\0","error 0 14 truncated"),
        (unit(b"\1",table=250),leaf,"error 1 250 truncated"),
    ]
    for info,abbrev,last in invalid:
        test(info=info,abbrev=abbrev,expected=last)
    print("Endian/offset widths, object tables, page boundaries, 64-bit values and",
          len(invalid)+1,"error cases passed",flush=True)

    # New standard form. Change only this application's authoring table.
    extension = tmp/"extended"
    shutil.copytree(APP,extension)
    path = extension/"tables/forms.xml"
    doc = ET.parse(path)
    ET.SubElement(doc.getroot(),"form",code="0x15",name="ref_udata",read="uleb",value="unit-ref")
    doc.write(path)
    # Point forward to the child at unit offset 129. Its predecessor has
    # a 113-byte block, so the reference needs two LEB128 bytes.
    declarations = decl(children=1,attrs=bytes([73,21,2,24])) + decl(code=2,tag=5) + b"\0"
    case = dict(info=unit(b"\1\x81\x01" + bytes([113]) + bytes(113) + b"\2\0"),abbrev=declarations)
    test(**case,expected="error 0 13 unsupported_form")
    build(extension,tmp/"extended-build")
    check(tmp,extension,tmp/"extended-build",crosscheck=crosscheck,**case,includes=("attr 73 21 3 129",),expected="done")
    print("Adding one forms.xml row enabled DW_FORM_ref_udata in XQuery, native C and standalone JS")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        suite(Path(work))
