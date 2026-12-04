"""Compiled document resources keep stable nodes and work after unlinking the originals."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import SXML, execute, make, targets

with TemporaryDirectory() as tmp:
    root = Path(tmp)
    xml = root/'book source.xml'
    xml.write_text('''<?catalog v?><book xmlns:b="urn:b" xml:lang="fr">
  <b:p>2 &amp; 3</b:p><!--note--><b:p><b:i a="é">一</b:i>end</b:p></book>''')
    (root/'broken.xml').write_text('<broken>')
    body = '''let $d:=doc('book.xml'),$book:=$d/book,$paras:=$book/*,$leaf:=$paras[2]/*,
      $other:=doc('other.xml')
      return ($arg, string(static-base-uri()),string($d),$paras ! name(.),
        string($leaf/@a),string($book/@xml:lang),string($book/comment()),string($d/processing-instruction()),
        string($leaf/ancestor::book is $book),string($d is doc('./book.xml')),
        string(document-uri($d)), string(empty(document-uri($book))), string(empty(document-uri(document {$d}))),
        string(doc-available('other.xml')),string($d is $other),string(deep-equal($d,$other)),
        string(not(doc-available('broken.xml'))),string(not(doc-available('absent.xml'))),
        string(not(doc-available('bad%ZZ'))),string(empty(doc(()))),string(doc-available(())),
        try {string(doc('broken.xml'))} catch err:FODC0002 {'broken'},
        try {string(doc('1:bad'))} catch err:FODC0005 {'invalid'},
        string(exists(doc('book.xml',{'strip-space':'none'})//text()[not(normalize-space())])),
        string(exists(doc('book.xml',{'strip-space':'all'})//text()[not(normalize-space())])),
        string($d is doc('book.xml',{'stable':true()})),
        string(doc('book.xml',{'strip-space':'all'}) is doc('book.xml',{'strip-space':'none'})),
        string(doc('book.xml',{'stable':false()}) is doc('book.xml',{'stable':false()})),
        string(empty(doc((),{}))),string(doc-available((),{})),
        try {string(doc-available('book.xml',{'unknown-option':true()}))} catch err:XPTY0004 {'unknown'},
        try {string(doc-available((),{'unknown-option':true()}))} catch err:XPTY0004 {'empty-unknown'})'''
    manifest = '''<application><interface entry="run"><function name="run" params="string" result="seq:string"/>
      <resource uri="https://example.test/pkg/book.xml" source="book source.xml"/>
      <resource uri="https://example.test/pkg/other.xml" source="book source.xml"/>
      <resource uri="https://example.test/pkg/broken.xml" source="broken.xml"/>
      </interface><query source="main.xq"/></application>'''
    (root/'app.xml').write_text(manifest)
    base = 'declare base-uri "https://example.test/pkg/"; '
    ref = root/'oracle.xq'
    # Native CLI maps doc() to local files, so replay the same tree operations
    # with file URIs and translate the expected document/base URI observations.
    oracle = 'declare base-uri "'+root.as_uri()+'/"; let $arg:="q" return serialize(array{'+body+'},map{"method":"json"})'
    oracle = oracle.replace("'book.xml'","'book source.xml'").replace("'./book.xml'","'./book source.xml'")
    (root/'other.xml').write_bytes(xml.read_bytes())
    ref.write_text(oracle)
    expected=json.loads(execute([SXML,'xquery','--method=text',ref]))
    expected[1]='https://example.test/pkg/'
    assert expected[11] in (xml.as_uri(),xml.as_uri().replace('%20',' ')),expected
    expected[11]='https://example.test/pkg/book.xml'
    outputs=[]
    for source, text in [('main.xq',base+'declare variable $arg as xs:string external; '+body),
                         ('library.xqm','module namespace m="urn:library"; '+base+'declare function m:run($arg as xs:string) {'+body+'};')]:
        (root/source).write_text(text)
        (root/'app.xml').write_text(manifest.replace('main.xq',source))
        out=root/(source+'.out')
        make(root,out)
        outputs.append(out)
    sheet=root/'sheet.xsl'
    sheet.write_text('''<xsl:stylesheet xmlns:xsl="http://www.w3.org/1999/XSL/Transform" version="3.0"
      xmlns:xs="http://www.w3.org/2001/XMLSchema" xml:base="https://example.test/pkg/">
      <xsl:param name="arg" as="xs:string" required="yes"/><xsl:template match="/">
      <xsl:sequence select="($arg,string(static-base-uri()),string(doc('book.xml')),string(document-uri(doc('book.xml'))))"/>
      </xsl:template></xsl:stylesheet>''')
    (root/'app.xml').write_text(manifest.replace('<query source="main.xq"/>','<stylesheet source="sheet.xsl"/>'))
    projected=root/'sheet.out'
    make(root,projected)
    for path in (xml,root/'broken.xml',root/'other.xml'):path.unlink()
    for out in outputs:
        got=targets(out,['q'])
        assert got==[expected],(got,expected)
    assert targets(projected,['q'])==[[expected[i] for i in (0,1,2,11)]]
    print('Main queries, library queries and a stylesheet navigated packaged documents offline on all three targets')
