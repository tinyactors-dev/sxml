"""Compile literal XML with SXML, including fresh node identities and catchable errors."""
from pathlib import Path
import tempfile
from check import targets
from checked import compile_all

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="string" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text('''declare variable $s as xs:string external;
        declare function local:doc(){parse-xml('<p:root xmlns:p="urn:p" p:id="a"><a>A</a><!--x--><?test y?></p:root>')};
        let $one:=local:doc(),$two:=local:doc(),
            $frag:=parse-xml-fragment('before<a/>after')
        return (string($one is $two),string($one/* is $one/*),name($one/*),name($one/*/@*),
                string(namespace-uri($one/*)),string($one/*/*[name()=$s]),string($one/*/comment()),
                string($one/*/processing-instruction()),string($frag),string(count(parse-xml(()))),
                string(parse-xml(xs:hexBinary('FFFE3C0061003E00E9003C002F0061003E00'))),
                string(base-uri(parse-xml('<r/>',{'base-uri':'https://site.test/data/'}))),
                string(count(parse-xml-fragment('<a> <b/> </a>',{'strip-space':'all'})//text())),
                try {string(parse-xml('<broken>'))} catch err:FODC0006 {'invalid'})''')
    compile_all(app,app/'out')
    assert targets(app/'out',['a','other'])==[
        ['false','true','p:root','p:id','urn:p',value,'x','y','beforeafter','0','é','https://site.test/data/','0','invalid']
        for value in ('A','')]
    print('XML literal/fragment identity, namespaces, dynamic paths and parse errors agree on all three targets')
