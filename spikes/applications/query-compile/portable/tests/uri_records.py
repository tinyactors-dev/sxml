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

    compare(Path(tmp),'parse-uri',BIND+"""
    let $input := $s?1, $flag := $s?2 eq 'yes',
        $opts := {'omit-default-ports':$flag,'unc-path':$flag,'allow-deprecated-features':not($flag)},
        $f := parse-uri#2
    return (try {
        let $r := $f($input,$opts), $p := $r?query-parameters
        return (type-of($r),$r instance of fn:uri-structure-record,build-uri($r,$opts),
            for $k in map:keys($r)
            return ($k, count($r($k)), if ($k ne 'query-parameters') then $r($k)
                   else if (exists($p)) then (for $q in map:keys($p) return ($q,count($p($q)),$p($q))) else ()),
            empty(parse-uri((),{'bad':1})))
    } catch * {local-name-from-QName($err:code)}) ! string(.)""",
        [[v,flag] for flag in ('yes','no') for v in (
            '', '#', '?x', '#frag', 'https://h:443/path?one=1&one=2&&x%20y=p+q#f%2F',
            'HTTP://a:p@[::1]:80/a//b/', 'http://[abc', 'ldap://[::1]trail', 'http://a@',
            'http://:7/a', 'http://h:9999999999999999999', 'relative/a+b%20c',
            'aa:', 'aa:/foo','aa://', 'aa:///', 'file:', 'FILE:////server/p','file:///C:/path',
            'C|/dir','\\\\server\\x', 'urn:demo:a/b', 'a+b/c', 'x#p?x','猫/%E7%8C%AB',
            'a%','z?q+=x&bare&x%20=a&&','///a', 'http://h/a?x#', '/')])
