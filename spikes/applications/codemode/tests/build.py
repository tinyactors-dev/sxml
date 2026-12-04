"""Cross-check application sources with SXML and vary each compiler input independently."""
import json
import os
from pathlib import Path
import shutil
import subprocess as sp
import tempfile
from xml.etree import ElementTree as ET

APP=Path(__file__).resolve().parents[1]
COMPILER=APP.parent/'query-compile'
CLI=os.environ.get('SXML','sxml')
HOST=(COMPILER/'machine/host.mjs').as_uri()
SCHEMA=COMPILER/'machine/code.xsd'
GRAMMAR_READER=APP.parent/'boundary-compile/parse-ixml.xq'


def build(app,work):
    sp.run([COMPILER/'compile-reference',app/'app.xml','--target','wasm','--out',work],check=True)


def reference(app,src,work):
    tree=work/'frontend.xml'
    tree.write_bytes(sp.check_output([CLI,'xquery','--param=grammar='+str(app/'guest.ixml'),
                                      '--param=source='+str(src),GRAMMAR_READER]))
    plan=work/'code.xml'
    plan.write_bytes(sp.check_output([CLI,'transform',app/'lower.xsl',tree]))
    sp.run([CLI,'validate','--schema='+str(SCHEMA),plan],check=True)
    return ET.parse(plan).getroot()


def run(work,src,inp):
    js=f"""import {{start,loadMachine}} from {json.dumps(HOST)};
import {{readFileSync}} from "node:fs";
const [src,input] = JSON.parse(readFileSync(0,'utf8'));
const {{event}}=start(loadMachine(readFileSync(process.argv[1])),src,input);
console.log(JSON.stringify(event));"""
    return json.loads(sp.check_output(['node','--input-type=module','-e',js,work/'machine.wasm'],
                                      input=json.dumps([src,inp]).encode()))


def change(path,old,new):
    s=path.read_text()
    assert s.count(old)==1,old
    path.write_text(s.replace(old,new))


with tempfile.TemporaryDirectory() as tmp:
    work=Path(tmp)
    app=work/'app'
    app.mkdir()
    for name in ('app.xml','control.xqm','lower.xsl','guest.ixml'):
        shutil.copy(APP/name,app)
    plan=reference(app, APP/'examples/deployments.guest',work)
    assert [n.get('name') for n in plan.iter('request')]==['listDeployments','getOwners']
    assert [n.tag for n in plan if n.tag in ('select','collect','unique')]==['select','collect','unique','collect']
    assert plan.find('.//if-null/str').get('value')=='unassigned'

    src=work/'unseen.guest'
    change(app/'guest.ixml','finish: -"return"','finish: -"yield"')
    src.write_text('yield input.items.map(x => x);')
    plan=reference(app,src,work)
    assert plan.find('collect/load').get('name')=='x'
    build(app,work)
    assert run(work,src.read_text(),{'items':[4,2]})['value']==[4,2]
    assert run(work,'return 1;',{})['code']=='syntax'

    change(app/'lower.xsl','<xsl:template match="projection"><collect',
           '<xsl:template match="projection"><select')
    change(app/'lower.xsl','select="expr"/></collect>','select="expr"/></select>')
    plan=reference(app,src,work)
    assert plan.find('select/load').get('name')=='x'
    build(app,work)
    assert run(work,src.read_text(),{'items':[False,True,False]})['value']==[True]

    change(app/'control.xqm','<move phase="waiting" action="yield"/>','<move phase="failed" action="refuse"/>')
    build(app,work)
    assert run(work,'yield await tools.any({});',{})['code']=='denied'
    change(app/'control.xqm','then <move phase="running" action="initialize"/>','then <move phase="running" action="accept"/>')
    bad=sp.run([COMPILER/'compile-reference',app/'app.xml','--target','wasm','--out',work/'bad'],capture_output=True,text=True)
    assert bad.returncode and 'invalid capability transition' in bad.stderr and not (work/'bad').exists()

    # Build an unrelated postfix language from scratch, using the same backend.
    (app/'guest.ixml').write_text('''program: number, -" ", number, -" same?".
number: digits.
digits: ["0"-"9"]+.
''')
    (app/'lower.xsl').write_text('''<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
<xsl:template match="program"><code><xsl:apply-templates/><eq/><done/></code></xsl:template>
<xsl:template match="number"><int value="{digits}"/></xsl:template>
</xsl:stylesheet>''')
    shutil.copy(APP/'control.xqm',app)
    src.write_text('12 12 same?')
    assert reference(app,src,work).find('eq') is not None
    build(app,work)
    assert run(work,src.read_text(),{})['value'] is True
    assert run(work,'12 9 same?',{})['value'] is False
print('SXML grammar and stylesheet reference, grammar/stylesheet/XQuery mutations, rejected transition and independent language passed.')
