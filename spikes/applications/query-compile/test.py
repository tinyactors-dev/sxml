"""Feed the same documents to the original XQuery API and independently linked native caller."""
import json
from pathlib import Path
import random
import subprocess as sp
import tempfile
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parent
FRONT = ROOT/"build/frontend"
QUERY = ROOT/"examples/unresolved.xq"
LISTED = ROOT/"examples/listed.xq"


def run(*cmd,data=None,ok=True):
    p=sp.run(list(map(str,cmd)),input=data,text=True,capture_output=True)
    if ok and p.returncode:
        raise AssertionError((cmd,p.stderr))
    return p


def compile_query(query,out):
    run(ROOT/"compile-reference",query,"--out",out)
    run("cc","-Wall","-Wextra","-Werror","-std=c17","-O2","-I",out,ROOT/"host.c",out/"libquery.a","-lexpat","-o",out/"run")
    names = {line.split()[-1] for line in run("nm","-u",out/"libquery.a").stdout.splitlines() if " U " in line}
    assert names == {"boundary_alloc","boundary_free"}, names
    return ET.parse(out/"plan.xml").getroot()


def compare(query,out,source,xml,expected=None):
    source.write_text(xml)
    param=ET.parse(out/"plan.xml").getroot().get("variable")
    # Each interpreter item has its own hex line, including an empty line for "".
    raw=run(FRONT,query,source,param,"document").stdout
    ref=[bytes.fromhex(line).decode() for line in raw.splitlines()]
    result=json.loads(run(out/"run",data=xml).stdout)
    assert result == ref, (xml,result,ref)
    if expected is not None:
        assert result == expected, (xml,result,expected)


def random_doc(seed):
    rng=random.Random(seed)
    root=ET.Element("article")
    parents=[root]
    for _ in range(rng.randrange(10,55)):
        tag=rng.choice(("cite","definition","section","{urn:other}cite"))
        row=ET.SubElement(rng.choice(parents),tag)
        if rng.randrange(4): row.set("id" if tag=="definition" else "ref",rng.choice(["","a","A","é","e\u0301","𐐷","a&b"]))
        if rng.randrange(5)==0: parents.append(row)
    return ET.tostring(root,encoding="unicode")


def verify(tmp):
    source=tmp/"input.xml"
    out=tmp/"native"
    p=compile_query(QUERY,out)
    assert p.get("keep")=="absent" and p.find("index/key").get("name")=="id"
    cases=[
        ("<other><article><cite ref='x'/></article></other>",[]),
        ("<article/>",[]),
        ("<article><cite ref='later'/><definition id='later'/><definition id='later'/></article>",[]),
        ("<article><definition/><cite/><cite ref=''/><cite ref='x'/><s><cite ref='x'/></s></article>",["","","x","x"]),
        ("<article><cite/><definition id=''/></article>",[]),
        ("<article xmlns:n='urn:n'><n:definition id='x'/><n:cite ref='ignored'/><cite n:ref='x'/><cite ref='x'/></article>",["","x"]),
        ("<article xmlns='urn:n'><cite xmlns='' ref='ignored'/></article>",[]),
        ("<article><cite ref='é'/><definition id='e&#x301;'/><cite ref='𐐷'/><cite ref='&#10;&amp;&quot;'/></article>",["é","𐐷",'\n&"']),
        ("<article><section><definition id='found'/><cite ref='found'/></section><cite ref='absent'/></article>",["absent"]),
        ("<article><!-- text --><cite ref='a'/><?a b?><cite ref='A'/><definition id='a'/></article>",["A"]),
        ("<article>"+"".join(f"<cite ref='k{i}'/>" for i in range(150))+
         "".join(f"<definition id='k{i}'/>" for i in range(0,150,2))+"</article>",[f"k{i}" for i in range(1,150,2)]),
    ]
    for xml,want in cases: compare(QUERY,out,source,xml,want)
    for seed in range(40): compare(QUERY,out,source,random_doc(seed))

    for mode,flag,code in [("unbound","--unbound","XPDY0002"),("atomic","--wrong-type","XPTY0004"),("empty","--wrong-type","XPTY0004")]:
        original=run(FRONT,QUERY,source,"doc",mode,ok=False)
        native=run(out/"run",flag,ok=False)
        assert original.returncode and native.returncode and code in original.stderr and code in native.stderr
    malformed="<article><cite ref='would-be-output'/></wrong>"
    source.write_text(malformed)
    for proc in (run(out/"run",data=malformed,ok=False),run(FRONT,QUERY,source,"doc","document",ok=False)):
        assert proc.returncode and not proc.stdout

    alternate=tmp/"other"
    plan=compile_query(LISTED,alternate)
    assert plan.get("keep")=="present" and plan.find("index/row").get("axis")=="child"
    ns="<shelf xmlns='urn:books' xmlns:k='urn:keys'>"
    compare(LISTED,alternate,source,ns+"<request k:code='x'/><book k:code='x'/><group><book k:code='y'/>"
            "<request k:code='y'/><request k:code='x'/></group><request code='x'/></shelf>",["x","x"])
    compare(LISTED,alternate,source,ns+"<book k:code=''/><request/></shelf>",[""])

    # Same row can contribute to both roles, with independently selected attributes.
    renamed=tmp/"changed.xq"
    text=QUERY.read_text()
    renamed.write_text(text.replace("$ids","$published").replace("$doc","$input")
                       .replace("article//definition","entries//entry").replace("article//cite","entries//entry")
                       .replace("@id","@publishes").replace("@ref","@uses"))
    compile_query(renamed,alternate)
    compare(renamed,alternate,source,"<entries><entry uses='x'/><entry publishes='x' uses='y'/></entries>",["y"])
    changed=[
        ("$key = $ids","$key eq $ids","unsupported specialization"),
        ("return $key","return $cite","unsupported specialization"),
        ("article//definition/@id","article//definition/@*","unsupported specialization"),
        ("not($key = $ids)","not($key = $missing)","XPST0008"),
        ("$doc as document-node()", "$doc as item()", "external document-node()"),
        ("return $key", "return (", "XPST0003"),
        ("http://www.w3.org/2005/xpath-functions/collation/codepoint","urn:unknown-collation","XQST0038"),
        ("collation/codepoint","collation/html-ascii-case-insensitive","requires Unicode codepoint collation"),
        ("declare variable", 'declare default element namespace "urn:n"; declare variable',None),
    ]
    for i,(before,after,msg) in enumerate(changed):
        q=tmp/f"variant{i}.xq"
        q.write_text(text.replace(before,after))
        if msg is None:
            compile_query(q,alternate)
            compare(q,alternate,source,"<article xmlns='urn:n'><cite ref='k'/></article>",["k"])
            continue
        bad=tmp/f"reject{i}"
        reject=run(ROOT/"compile-reference",q,"--out",bad,ok=False)
        assert reject.returncode and msg in reject.stderr and q.name in reject.stderr,(q,reject.stderr)
        assert not bad.exists()
        if after == "$key eq $ids":
            source.write_text("<article><definition id='a'/><definition id='a'/><cite ref='a'/></article>")
            oracle=run(FRONT,q,source,"doc","document",ok=False)
            assert oracle.returncode and "XPTY0004" in oracle.stderr
        if after == "collation/html-ascii-case-insensitive":
            source.write_text("<article><definition id='A'/><cite ref='a'/></article>")
            assert run(FRONT,q,source,"doc","document").stdout == ""
    print("55 document comparisons, 3 binding errors, malformed input, 8 rejected source variants; archive imports verified.")


if __name__=="__main__":
    with tempfile.TemporaryDirectory() as work: verify(Path(work))
