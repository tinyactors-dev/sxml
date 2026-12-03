module namespace std = "urn:sxml:compiler:standard:uris";

declare %private function std:boolean-option($value as xs:boolean) as xs:boolean { $value };

declare %private function std:options($options as map(*)?) as map(*) {
    if (empty($options)) then {}
    else map:merge(for $key in map:keys($options)
        return typeswitch ($key)
        case xs:QName return
            if (string(namespace-uri-from-QName($key)) ne '') then () else error(xs:QName('err:XPTY0004'))
        case xs:string | xs:untypedAtomic | xs:anyURI return
            if (string($key) = ('allow-deprecated-features','omit-default-ports','unc-path'))
            then map:entry(string($key),std:boolean-option($options($key))) else error(xs:QName('err:XPTY0004'))
        default return error(xs:QName('err:XPTY0004')))
};

declare %private function std:scheme($scheme as xs:string?) as xs:string {
    translate($scheme,'ABCDEFGHIJKLMNOPQRSTUVWXYZ','abcdefghijklmnopqrstuvwxyz')
};

declare %private function std:opaque($scheme as xs:string) as xs:boolean {
    $scheme = ('jar','mailto','news','tag','tel','urn')
};

declare %private function std:default-port($scheme as xs:string,$port as xs:integer?) as xs:boolean {
    $port = {'http':80,'https':443,'ftp':21,'ssh':22}($scheme)
};

declare %private function std:escape($s as xs:string,$extra as xs:string) as xs:string {
    string-join(for $c in string-to-codepoints($s)
        let $ch := codepoints-to-string($c)
        return if ($c le 32 or contains('%#[]'||$extra,$ch)) then encode-for-uri($ch) else $ch)
};

declare function std:build-uri($parts as fn:uri-structure-record) as xs:string { std:build-uri($parts,()) };

declare function std:build-uri($parts as fn:uri-structure-record,$options as map(*)?) as xs:string {
    let $opts := std:options($options),
        $scheme := $parts?scheme, $lower := std:scheme($scheme),
        $opaque := $parts?hierarchical = false() or std:opaque($lower),
        $prefix := if (empty($scheme)) then '' else $scheme||
                   (if ($opaque) then ':' else if ($lower eq 'file' and $opts?unc-path) then ':////' else '://'),
        $user := $parts?userinfo[$opts?allow-deprecated-features or substring-after(.,':') eq ''],
        $host := $parts?host,
        $port := $parts?port[not($opts?omit-default-ports and std:default-port($lower,.))],
        $authority := if (exists(($host,$user,$port))) then
                      (if (exists($user)) then $user||'@' else '')||$host||(if (exists($port)) then ':'||$port else '')
                      else $parts?authority,
        $path := if (exists($parts?path-segments)) then
                 string-join(for $seg in $parts?path-segments return if ($opaque) then $seg else std:escape($seg,'/?'),'/')
                 else $parts?path,
        $params := $parts?query-parameters,
        $queries := if (exists($params)) then
                    (for $k in map:keys($params), $v in $params($k) return
                     (if ($k eq '') then '' else std:escape($k,'=&amp;+')||'=')||std:escape($v,'=&amp;+'))
                    else $parts?query[. ne '']
    return $prefix||(if (empty($scheme) and exists($authority)) then '//' else '')||$authority||$path||
           (if (exists($queries)) then '?'||string-join($queries,'&amp;') else '')||
           (if (exists($parts?fragment)) then '#'||std:escape($parts?fragment,'') else '')
};

declare %private function std:before($text as xs:string,$delimiter as xs:string) as xs:string {
    if (contains($text,$delimiter)) then substring-before($text,$delimiter) else $text
};

declare %private function std:strip-slashes($s as xs:string) as xs:string {
    let $first := (for $cp at $i in string-to-codepoints($s) where $cp ne 47 return $i)[1]
    return if (exists($first)) then substring($s,$first) else ''
};

declare %private function std:host-port($authority as xs:string,$scheme as xs:string,$options as map(*)) as map(*) {
    let $user := if (contains($authority,'@')) then substring-before($authority,'@') else (),
        $candidates := (if (exists($user)) then substring-after($authority,'@') else (),$authority),
        $bracket := $candidates[matches(.,'^\[[^\]]*\](:[^:]*)?$')][1],
        $plain := $candidates[matches(.,'^[^:]+(:[^:]*)?$')][1],
        $host := if (exists($bracket)) then substring-before($bracket,']')||']'
                 else if (some $c in $candidates satisfies starts-with($c,'[')) then error(xs:QName('err:FOUR0001'))
                 else if (exists($plain)) then std:before($plain,':') else (),
        $digits := if (exists($bracket)) then substring-after(substring-after($bracket,']'),':') else substring-after($plain,':'),
        $port := if (matches($digits,'^[0-9]{1,18}$')) then xs:integer($digits) else ()
    return {'host':$host, 'port':$port[not($options?omit-default-ports and std:default-port($scheme,.))],
            'userinfo':$user[$options?allow-deprecated-features or substring-after(.,':') eq '']}
};

declare %private function std:query-parameters($query as xs:string?) as map(*)? {
    if (empty($query)) then () else
    map:merge(for $token in tokenize($query,'&amp;')
        let $key := if (contains($token,'=')) then substring-before($token,'=') else '',
            $value := if (contains($token,'=')) then substring-after($token,'=') else $token
        return map:entry(decode-from-uri(translate($key,'+',' ')),decode-from-uri(translate($value,'+',' '))),
        {'duplicates':'combine'})
};

declare function std:parse-uri($value as xs:string?) as fn:uri-structure-record? {
    std:parse-uri($value,())
};

declare function std:parse-uri($value as xs:string?,$options as map(*)?) as fn:uri-structure-record? {
    if (empty($value)) then () else
    let $opts := std:options($options), $text := translate($value,'\','/'),
        $fragment := substring-after($text,'#')[. ne ''], $before := std:before($text,'#'),
        $query := substring-after($before,'?')[. ne ''], $main := std:before($before,'?'),
        $given := substring-before($main,':')[matches(.,'^[a-zA-Z][a-zA-Z0-9+\.\-]+$')],
        $rest := if (exists($given)) then substring-after($main,':') else $main,
        $stripped := std:strip-slashes($rest),
        $drive := (empty($given) or std:scheme($given) eq 'file') and matches($stripped,'^[a-zA-Z][:|]'),
        $scheme := ($given, if ($drive or $opts?unc-path) then 'file' else ())[1],
        $lower := std:scheme($scheme), $file := $lower eq 'file',
        $path0 := if ($drive) then '/'||substring($stripped,1,1)||':'||substring($stripped,3) else $rest,
        $hier := if (std:opaque($lower)) then false() else if ($lower = ('file','ftp','http','https')) then true()
                 else if ($path0 ne '') then starts-with($path0,'/') else (),
        $unc := $file and $opts?unc-path and starts-with($path0,'//') and $stripped ne '',
        $filebody := if ($file) then std:strip-slashes($path0) else '',
        $filepath := if (not($file)) then () else if ($unc) then '//'||$filebody
                     else if (starts-with($path0,'/') and matches($filebody,'^[a-zA-Z]:/')) then $filebody
                     else if (starts-with($path0,'/')) then '/'||$filebody else $path0,
        $split := not($file) and $hier and starts-with($path0,'//') and string-length($path0) gt 2,
        $tail := substring($path0,3),
        $authority := if ($split) then std:before($tail,'/')[. ne ''] else (),
        $path := (if ($file and $unc) then $filepath else if ($file and starts-with($path0,'/')) then '/'||$filebody
                  else if ($split) then substring($tail,string-length($authority)+1) else $path0)[. ne ''],
        $host := if (exists($authority)) then std:host-port($authority,$lower,$opts) else {}
    return {'uri':$value, 'scheme':$scheme,
            'absolute':if (exists($given) and empty($fragment) and not($hier = false())) then true() else (),
            'hierarchical':$hier, 'authority':$authority, 'userinfo':$host?userinfo, 'host':$host?host, 'port':$host?port,
            'path':$path, 'query':$query, 'fragment':$fragment ! decode-from-uri(.),
            'path-segments':tokenize($path,'/') ! decode-from-uri(.), 'query-parameters':std:query-parameters($query),
            'filepath':(if ($file) then $filepath else if (empty($scheme)) then $path else ()) ! decode-from-uri(.)}
};

(: RFC 3986 resolution preserves raw components, including an explicitly
   empty query or fragment and the original spelling of percent escapes. :)
declare %private function std:reference($text as xs:string) as map(*) {
    let $main := std:before($text,'#'), $path := std:before($main,'?'),
        $head := std:before($path,'/'), $scheme := if (contains($head,':')) then substring-before($head,':') else (),
        $rest := if (exists($scheme)) then substring-after($path,':') else $path,
        $authority := if (starts-with($rest,'//')) then std:before(substring($rest,3),'/') else (),
        $letters := 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ',
        $invalid-percent := some $i in 1 to string-length($text) satisfies
            substring($text,$i,1) eq '%' and (string-length($text) - $i lt 2 or
              translate(substring($text,$i + 1,2),'0123456789abcdefABCDEF','') ne '')
    return if ($invalid-percent or contains(substring-after($text,'#'),'#') or
               (exists($scheme) and ($scheme eq '' or not(contains($letters,substring($scheme,1,1))) or
                 translate($scheme,$letters||'0123456789+-.','') ne ''))) then error(xs:QName('err:FORG0002'))
        else {'scheme':$scheme,'authority':$authority,
              'path':if (exists($authority)) then substring($rest,string-length($authority)+3) else $rest,
              'query':if (contains($main,'?')) then '?'||substring-after($main,'?') else (),
              'fragment':if (contains($text,'#')) then '#'||substring-after($text,'#') else ()}
};

declare %private function std:dot-segments($path as xs:string,$out as xs:string) as xs:string {
    if ($path = ('','.','..')) then $out
    else if (starts-with($path,'../')) then std:dot-segments(substring($path,4),$out)
    else if (starts-with($path,'./') or starts-with($path,'/./')) then std:dot-segments(substring($path,3),$out)
    else if ($path eq '/.') then $out||'/'
    else if ($path eq '/..' or starts-with($path,'/../')) then
        std:dot-segments(if ($path eq '/..') then '/' else substring($path,4),substring-before-last($out,'/'))
    else let $leading := if (starts-with($path,'/')) then '/' else '',
             $part := $leading||std:before(substring($path,string-length($leading)+1),'/')
         return std:dot-segments(substring($path,string-length($part)+1),$out||$part)
};

declare function std:resolve-reference($href as xs:string?,$base as xs:string?,$static as xs:string?) as xs:string? {
    if (empty($href)) then ()
    else let $r := std:reference($href)
         return if (exists($r?scheme)) then $href
         else if (empty(($base,$static))) then error(xs:QName('err:FONS0005'))
         else let $b := std:reference(($base,$static)[1]), $authority := ($r?authority,$b?authority)[1],
                  $inherit := empty($r?authority) and $r?path eq '',
                  $path := if ($inherit) then $b?path
                           else if (exists($r?authority) or starts-with($r?path,'/')) then std:dot-segments($r?path,'')
                           else let $directory := if (contains($b?path,'/')) then substring-before-last($b?path,'/')||'/'
                                                  else if (exists($b?authority) and $b?path eq '') then '/' else ''
                                return std:dot-segments($directory||$r?path,''),
                  $query := if ($inherit) then ($r?query,$b?query)[1] else $r?query
              return if (empty($b?scheme)) then error(xs:QName('err:FORG0002'))
                     else $b?scheme||':'||(if (exists($authority)) then '//'||$authority else '')||
                          $path||$query||$r?fragment
};

declare function std:text-resource-uri($href as xs:string, $base as xs:string) as xs:string? {
    try { std:resolve-reference($href, $base, ()) } catch err:FORG0002 | err:FONS0005 { () }
};

declare function std:node-base($n as xnode(), $origin as xs:string) as xs:anyURI? {
    if ($n instance of namespace-node() or
        (empty($n/parent::node()) and not($n instance of (element() | document-node() | processing-instruction()))))
    then () else
    let $base := fold-left($n/ancestor-or-self::*/@xml:base, $origin,
        function($parent,$attr) {
            let $ref := string($attr)
            return if ($parent eq '') then $ref else std:resolve-reference($ref,$parent,())
        })
    return if ($base eq '') then () else xs:anyURI($base)
};
