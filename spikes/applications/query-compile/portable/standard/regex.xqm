module namespace std = "urn:sxml:compiler:standard:regex";

declare %private function std:group($text as xs:string, $bounds as xs:integer+,
                                    $nr as xs:integer, $name as xs:string) as fn:captured-group-record {
    { 'value':substring($text,$bounds[1],$bounds[2]), 'position':$bounds[1],
      'nr':$nr, 'name':$name[. ne ''] }
};

declare function std:segment($text as xs:string, $ranges as array(*),
                             $names as array(*)) as fn:matching-segment-record {
    let $whole := $ranges(1)
    return { 'substring':substring($text,$whole[1],$whole[2]), 'position':$whole[1],
             'groups':map:merge(for $i in 1 to array:size($names)
                                let $bounds := $ranges($i + 1), $name := $names($i)
                                where exists($bounds)
                                return map:entry(if ($name eq '') then $i else $name,
                                                 std:group($text,$bounds,$i,$name))) }
};

(: Read $N. The first digit always belongs to the marker. Later digits belong
   only while the resulting number still identifies a group. :)
declare %private function std:number-marker($digits as xs:string, $count as xs:integer) {
    let $len := string-length($digits),
        $nonzero := (for $i in 1 to $len where substring($digits,$i,1) ne '0' return $i)[1],
        $start := ($nonzero,$len + 1)[1],
        $width := min(($len - $start + 1,string-length(string($count)))),
        $used := (for $n in reverse(1 to $width)
                  where xs:integer(substring($digits,$start,$n)) le $count return $n)[1],
        $end := max((1,$start - 1 + ($used,0)[1]))
    return (if ($end lt $start) then 0 else xs:integer(substring($digits,$start,$end - $start + 1)),
            substring($digits,$end + 1)[. ne ''])
};

declare %private function std:parts($text as xs:string, $names as array(*)) as xs:anyAtomicType* {
    for $token in matching-segments($text,'[^$\\]+|\\.?|\$<[^>]*>?|\$[0-9]*','s')?substring
    return if (starts-with($token,'\')) then
        if ($token = ('\\','\$')) then substring($token,2) else error(xs:QName('err:FORX0004'))
    else if (starts-with($token,'$<')) then
        let $name := substring($token,3,string-length($token) - 3),
            $nr := index-of($names?*,$name)
        return if ($name ne '' and ends-with($token,'>') and exists($nr)) then $nr[1]
               else error(xs:QName('err:FORX0004'))
    else if ($token eq '$') then error(xs:QName('err:FORX0004'))
    else if (starts-with($token,'$')) then std:number-marker(substring($token,2),array:size($names))
    else $token
};

declare function std:replacement($replacement as item()?, $names as array(*), $quoted as xs:boolean)
    as function(fn:matching-segment-record) as xs:string {
    if ($replacement instance of function(*)) then
        function($m) {
            string($replacement(xs:untypedAtomic($m?substring),
                                map:merge(for $k in map:keys($m?groups)
                                          return map:entry($k,xs:untypedAtomic($m?groups($k)?value)))))
        }
    else let $s := string($replacement)
         return if ($quoted or not(contains($s,'$') or contains($s,'\'))) then function($m){ $s }
                else let $parts := std:parts($s,$names)
                     return function($m){
                         string-join(for $p in $parts return
                             if ($p instance of xs:string) then $p
                             else if ($p eq 0) then $m?substring
                             else if ($p le array:size($names)) then
                                 $m?groups(($names($p)[. ne ''],$p)[1])?value
                             else ())
                     }
};
