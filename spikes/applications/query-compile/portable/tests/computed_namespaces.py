from pathlib import Path
import tempfile
from coverage import BIND,compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'computed-namespaces',BIND+'''
       let $prefix:=$s?1,$uri:=$s?2
       return (try {
         let $n:=namespace {$prefix} {$uri}, $x:=<e>{$n}</e>
         return (type-of($n),name($n),string($n),count($n/..),namespace-uri-for-prefix($prefix,$x),
                 count(in-scope-prefixes(<e>{$n,$n}</e>)),
                 try {count(document {'x',$n})} catch * {local-name-from-QName($err:code)},
                 try {count(document {<e/>,attribute a {$uri}})} catch * {local-name-from-QName($err:code)},
                 try {in-scope-prefixes(<e>{'x',$n}</e>)} catch * {local-name-from-QName($err:code)},
                 try {in-scope-prefixes(<e>{namespace #p {'urn:fixed'},$n}</e>)} catch * {local-name-from-QName($err:code)})
       } catch * {local-name-from-QName($err:code)}) ! string(.)''',
       [['p','urn:p'],['p','urn:fixed'],['q','urn:fixed'],[' p ','  urn:trim  '],['','urn:default'],
        ['xml','http://www.w3.org/XML/1998/namespace'],['Z','http://www.w3.org/XML/1998/namespace'],
        ['xmlns','urn:x'],['xml','urn:x'],['p','http://www.w3.org/2000/xmlns/'],['inv:alid','x'],['p','']])

    compare(Path(tmp),'constructed-names', '''declare default element namespace "urn:default";
      declare namespace p="urn:outer"; '''+BIND+'''
      let $key := switch($s?2)
                     case 'qname' return QName($s?3,$s?1)
                     case 'node' return <name>{$s?1}</name>
                     case 'uri' return xs:anyURI($s?1)
                     case 'int' return 17
                     default return $s?1
      return (
        try {name(processing-instruction {[$key]} {'v'})} catch * {local-name-from-QName($err:code)},
        try {let $n:=element {$key} {} return (name($n),namespace-uri($n))} catch * {local-name-from-QName($err:code)},
        try {let $n:=attribute {$key} {'v'} return (name($n),namespace-uri($n))} catch * {local-name-from-QName($err:code)},
        <inside xmlns:p="urn:inner">{try {namespace-uri(element {$key} {})} catch * {local-name-from-QName($err:code)}}</inside>/string()
      ) ! string(.)''',
      [[s,'text',''] for s in ('p:x','name','  猫  ','unknown:x','bad name','p:','Q{ urn:a  b }p:x','Q{}x',
                           'Q{u{r}x','Q{urn:ns}x','Q{http://www.w3.org/XML/1998/namespace}lang','xml:lang','xmlns')]
      + [['p:x','node',''],['p:x','uri',''],['x','int',''],['x','qname','urn:ns'],['p:z','qname','urn:other']])

    compare(Path(tmp),'namespace-inheritance',BIND+'''
      let $deep:=<child xmlns:p="urn:shadow"><leaf/></child>,
          $root:=element root {namespace q {$s?1},namespace p {$s?2},
                              element {QName('urn:outer','o:nested')} {$deep}},
          $copy:=document {$root}
      return for $n in $copy/descendant::*
          return (local-name($n),count($n/ancestor::*),count($n/descendant::*),
                  for $p in sort(in-scope-prefixes($n))
                  return $p||'='||namespace-uri-for-prefix($p,$n)) ! string(.)''',
      [['urn:a','urn:b'],['urn:b','urn:a'],['urn:same','urn:same']])

    for preserve in ('preserve','no-preserve'):
        for inherit in ('inherit','no-inherit'):
            compare(Path(tmp),preserve+'-'+inherit,
                'declare copy-namespaces '+preserve+', '+inherit+'; '+BIND+'''
                let $nested:=element outer {namespace outside {$s?1},
                      element inner {namespace inside {$s?2},attribute {QName($s?2,'a:id')} {'1'}}},
                    $copy:=element top {namespace added {'urn:added'},$nested}
                return for $n in $copy/descendant-or-self::*
                       return (local-name($n),for $p in sort(in-scope-prefixes($n))
                            return $p||'='||namespace-uri-for-prefix($p,$n))''',
                [['urn:one','urn:two'],['urn:two','urn:one']])
