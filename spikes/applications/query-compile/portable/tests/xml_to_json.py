from pathlib import Path
import re
import tempfile
from coverage import BIND, compare

with tempfile.TemporaryDirectory() as tmp:
    ns=' xmlns="http://www.w3.org/2005/xpath-functions"'
    cases=['<number>+001.000E-05</number>','<number>-.1e-0</number>','<number>NaN</number>','<null> </null>',
        '<map><array key="a/b"><boolean>1</boolean><number>00.</number><null/></array></map>',
        r'<map><null key="\u0041" escaped-key="true"/><number key="A">1</number></map>',
        r'<map><null key="A"/><number key="A">1</number></map>',r'<string escaped="true">\uDFFF\/ x / " \n</string>',
        r'<string escaped="true">\u123</string>',r'<string escaped="true">\q</string>','<null>x</null>',
        '<string key="root">a/b"</string>','<array><null key="x"/></array>','<map><null/></map>',
        '<map><number key="1">-0.0</number></map>','<array>text</array>','<string unknown="true"/>',
        '<string escaped="bad"/>','<s>&amp;</s>','<string> a <!--x--> b <?pi x?> c </string>',
        '<array><string>one</string><map><number key="n">012</number></map></array>']
    cases.extend([r'<string escaped="true">\\\n\\tail</string>',r'<string escaped="true">\\</string>',
        r'<string escaped="true">\</string>',r'<map><null key="\uD83D\uDE00" escaped-key="1"/><null key="😀"/></map>',
        '<string>{$s?4}</string>'])
    branches = ' '.join('case '+str(i)+' return '+re.sub(r'^<([a-z]+)',r'<\1'+ns,doc)
                      for i,doc in enumerate(cases))
    compare(Path(tmp),'xml-to-json',BIND+'let $e:=switch(xs:integer($s?1)) '+branches+
            " default return () "+'''let $d:=document {$e},$opts:=map{'indent':$s?2 eq 'yes','escape-solidus':$s?3 eq 'yes'}
        return (try {xml-to-json($d,$opts)} catch * {local-name-from-QName($err:code)},
                try {xml-to-json($d/*)} catch * {local-name-from-QName($err:code)},
                count(xml-to-json(()))) ! string(.)''',
        [[str(i),'yes' if i%2==0 else 'no','no' if i%3==0 else 'yes','"a/猫"\n'] for i in range(len(cases))])

    compare(Path(tmp),'xml-to-json-options',BIND+'''let $node:=<string xmlns="http://www.w3.org/2005/xpath-functions">/</string>,
        $key:=switch($s?1) case 'extension' return QName('urn:ext','x')
               case 'qname' return QName('','indent') case 'int' return 1 default return $s?1,
        $v:=switch($s?2) case 'empty' return () case 'two' return (true(),false())
               case 'untyped' return xs:untypedAtomic('false') default return true()
        return try { xml-to-json($node,map{$key : $v}) } catch * {local-name-from-QName($err:code)}''',
        [['indent','empty'],['indent','two'],['escape-solidus','untyped'],['outdent','yes'],
         ['extension','yes'],['qname','yes'],['int','yes']])
