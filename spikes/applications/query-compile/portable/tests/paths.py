from pathlib import Path
import tempfile
from coverage import BIND, compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'paths',BIND+'''
        let $doc:=document {<r xmlns:u="urn:T"><u:c/><u:c a="1">before<!--c--><?p a?>after</u:c></r>},
            $r:=$doc/*,$c:=$r/Q{urn:T}c[2],$p:=map{'lexical':$s?1 eq 'yes','indexes':$s?2 eq 'yes'},
            $ns:=map{'namespaces':map{'q':'urn:T','':''}},
            $key:=$s?3, $tree:=jtree([map{$key:'value',xs:date('2000-01-01'):1}])
        return (path($doc),path($c),$c/(@*|node()) ! path(.,$p),
                $c/(@*|node()) ! path(.,$ns),path($c,map{'origin':$r}), try {path($c,map{'origin':$c})} catch * {local-name-from-QName($err:code)},
                try {path($r,map{'origin':$c})} catch * {local-name-from-QName($err:code)},
                $tree/descendant::node() ! path(.),path(attribute x {'x'}),path(()),
                path(<s><s/></s>/s))''',
        [['yes','yes','a'],['no','yes','He said "yes"'],['yes','no','132'],['no','no','']])
