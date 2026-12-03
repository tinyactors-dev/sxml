"""A held-out meter layout, an editable IR pass, and fail-closed diagnostics."""
import subprocess as sp
from xml.etree import ElementTree as E
from check import COMPILER,TEST,execute,make,targets

def suite(work):
    app=work/'meter'
    app.mkdir()
    manifest=app/'app.xml'
    manifest.write_text('''<application><interface entry="decode">
      <record name="Sample"><field name="more" type="u32"/><field name="channel" type="u32"/><field name="reading" type="u32"/></record>
      <static name="channel" type="u32"/><static name="reading" type="u32"/>
      <function name="decode" params="array:u32" result="Sample"/>
    </interface><query source="meter.xqm"/></application>''')
    source=app/'meter.xqm'
    module='''module namespace m="urn:heldout:meter";
      declare variable $m:channel := xs:integer(doc("layout.xml")/meter/@channel);
      declare variable $m:reading := xs:integer(doc("layout.xml")/meter/@reading);
      declare function m:decode($bytes as array(*)) as map(*) {
        if (array:size($bytes) lt 2) then map{"more":2 - array:size($bytes),"channel":0,"reading":0}
        else map{"more":0,"channel":$bytes($m:channel),"reading":$bytes($m:reading)+0}
      };'''
    source.write_text(module)
    out=work/'meter-out'
    for channel,reading in [(1,2),(2,1)]:
        (app/'layout.xml').write_text(f'<meter channel="{channel}" reading="{reading}"/>')
        make(app,out)
        expected=[{'more':1,'channel':0,'reading':0},{'more':0,'channel':[7,43][channel-1],'reading':[7,43][reading-1]}]
        assert targets(out,[[7],[7,43]])==expected
    before=E.parse(out/'lowered.xml')
    execute([COMPILER/'compile',manifest,'--target','all','--out',out,'--emit-ir','--pass',COMPILER/'portable/fold-add-zero.xsl'])
    after=E.parse(out/'lowered.xml')
    assert len(list(after.iter('add')))<len(list(before.iter('add')))
    execute(['cc','-I',out,TEST/'native.c',out/'libapp.a','-o',out/'native'])
    assert targets(out,[[7],[7,43]])==expected
    invalid=work/'invalid.xsl'
    invalid.write_text('''<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
      <xsl:mode on-no-match="shallow-copy"/><xsl:template match="register"><register name="undeclared"/></xsl:template></xsl:stylesheet>''')
    def reject(expected,*extra):
        r=sp.run([COMPILER/'compile',manifest,'--target','js','--out',work/'reject',*extra],capture_output=True,text=True)
        assert r.returncode and expected in r.stderr and not (work/'reject/app.mjs').exists(),r.stderr
    reject('undefined IR register','--pass',invalid)
    source.write_text(module.replace('$bytes($m:reading)+0','sum($bytes?*)'))
    make(app,out)
    assert (out/'semantic.xml').is_file()
    assert targets(out,[[7],[7,43]])==[
        {'more':1,'channel':0,'reading':0},{'more':0,'channel':43,'reading':50}]
    source.write_text(module.replace('$bytes($m:reading)+0','"word"'))
    reject('expected u32')
    print('held-out vocabulary: two field layouts, an XSLT IR rewrite, checked fallback for sum(), and two rejection checks passed',flush=True)
