module namespace std = "urn:sxml:compiler:standard:message-codes";

(: The stylesheet frontend supplies the instruction's in-scope prefix map and
   its fallback QName. An error code has no default element namespace. :)
declare function std:error-code($raw as xs:string, $namespaces as map(*), $fallback as xs:QName) as xs:QName {
    let $text := replace($raw,'^\s+|\s+$',''),
        $expanded := starts-with($text,'Q{'),
        $prefix := if ($expanded) then '' else substring-before($text,':'),
        $local := if ($expanded) then substring-after($text,'}')
                  else if (contains($text,':')) then substring-after($text,':') else $text,
        $uri := if ($expanded) then substring-before(substring($text,3),'}')
                else if ($prefix ne '') then $namespaces($prefix) else ''
    return if (empty($uri) or contains($uri,'{') or starts-with($text,':') or
               ($prefix ne '' and not(matches($prefix,'^[\i-[:]][\c-[:]]*$'))) or
               not(matches($local,'^[\i-[:]][\c-[:]]*$'))) then $fallback
           else QName($uri,$local)
};
