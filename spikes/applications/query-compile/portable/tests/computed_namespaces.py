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
                 try {in-scope-prefixes(<e>{'x',$n}</e>)} catch * {local-name-from-QName($err:code)},
                 try {in-scope-prefixes(<e>{namespace #p {'urn:fixed'},$n}</e>)} catch * {local-name-from-QName($err:code)})
       } catch * {local-name-from-QName($err:code)}) ! string(.)''',
       [['p','urn:p'],['p','urn:fixed'],['q','urn:fixed'],[' p ','  urn:trim  '],['','urn:default'],
        ['xml','http://www.w3.org/XML/1998/namespace'],['Z','http://www.w3.org/XML/1998/namespace'],
        ['xmlns','urn:x'],['xml','urn:x'],['p','http://www.w3.org/2000/xmlns/'],['inv:alid','x'],['p','']])
