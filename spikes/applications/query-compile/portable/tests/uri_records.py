"""Build URIs from runtime records, including typed structural coercion."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'build-uri',BIND+"""
    let $seg := $s?1, $scheme := $s?2, $omit := $s?3 eq 'yes',
        $r := {'scheme':$scheme, 'host':'h', 'userinfo':'alice:p', 'port':443,
               'path-segments':('',$seg,''), 'path':'ignore',
               'query-parameters':{'':($seg,''),'a&amp;+':('x',$seg)},'fragment':$seg},
        $opt := {'omit-default-ports':$omit,'allow-deprecated-features':not($omit),
                 'unc-path':xs:untypedAtomic(if ($omit) then '1' else '0')},
        $f := build-uri#2
    return (build-uri($r),$f($r,$opt),build-uri({'authority':'h','query':'raw=1','fragment':''}),
        build-uri({'scheme':'z','hierarchical':false(),'path-segments':('/',$seg)}),
        try {build-uri({'port':$seg})} catch * {local-name-from-QName($err:code)},
        try {build-uri({'unknown':$seg})} catch * {local-name-from-QName($err:code)},
        try {build-uri({}, {'unc-path':$seg})} catch * {local-name-from-QName($err:code)},
        build-uri({}, {QName('urn:x','unused'):42}))""",
        [['/a+b?#[]%', 'https','yes'],['a b&猫','FILE','yes'],['','mailto','no'],['𓆑/@','FTP','no'],['\n','https','no']])
