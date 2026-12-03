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

declare function std:build-uri($parts as map(*)) as xs:string { std:build-uri($parts,()) };

declare function std:build-uri($parts as map(*),$options as map(*)?) as xs:string {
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
