module namespace std = "urn:sxml:compiler:standard:regex";
declare default element namespace "http://www.w3.org/2005/xpath-functions";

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

declare function std:regex-groups($groups as map(*)?) as map(*) { ($groups,map{})[1] };
declare function std:regex-groups() as map(*) { map{} };
declare function std:regex-group($key as xs:anyAtomicType, $groups as map(*)?) as xs:string {
    string($groups?($key)?value)
};
declare function std:regex-group($key as xs:anyAtomicType) as xs:string { '' };

declare %private function std:end($group as map(*)) as xs:integer {
    $group?position + string-length($group?value)
};

(: Captures in repeated groups can finish outside their syntactic parent.
   Choose the open ancestor by interval and parentheses. An empty capture
   on a shared boundary nests only when the parentheses enclose it. :)
declare %private function std:place($layout as map(*), $g as map(*), $ancestors as array(*)) as map(*) {
    let $stack := $layout?stack[std:end(.) gt $g?position or
                                (std:end(.) eq $g?position and ?nr = $ancestors($g?nr))],
        $top := foot($stack)
    return if (exists($top) and not($top?nr = $ancestors($g?nr) and std:end($g) le std:end($top)))
           then $layout
           else { 'stack':($stack,$g), 'parents':map:put($layout?parents,$g?nr,($top?nr,0)[1]) }
};

declare %private function std:content($text as xs:string, $start as xs:integer, $end as xs:integer,
                                      $ordered as map(*)*, $parents as map(*), $parent as xs:integer) as node()* {
    let $children := $ordered[$parents(?nr) eq $parent]
    return (for $g at $i in $children
            let $previous := if ($i eq 1) then $start else std:end($children[$i - 1])
            return (text {substring($text,$previous,$g?position - $previous)},
                    <group nr="{$g?nr}">{
                        if (exists($g?name)) then attribute name {$g?name} else (),
                        std:content($text,$g?position,std:end($g),$ordered,$parents,$g?nr)
                    }</group>),
            let $last := if (exists($children)) then std:end(foot($children)) else $start
            return text {substring($text,$last,$end - $last)})
};

declare %private function std:match($text as xs:string, $m as map(*), $ancestors as array(*),
                                    $lookahead as xs:integer*) as element(match) {
    let $groups := $m?groups?*,
        $ordered := for $g in $groups where not($g?nr = $lookahead)
                    order by $g?position, string-length($g?value) descending, $g?nr return $g,
        $layout := fold-left($ordered,{'stack':(),'parents':map{}},
                             function($layout,$g){std:place($layout,$g,$ancestors)})
    return <match>{
        std:content($text,$m?position,$m?position + string-length($m?substring),$ordered,$layout?parents,0),
        for $g in $groups where $g?nr = $lookahead order by $g?nr
        return <lookahead-group nr="{$g?nr}" position="{$g?position}" value="{$g?value}">{
            if (exists($g?name)) then attribute name {$g?name} else ()
        }</lookahead-group>
    }</match>
};

declare function std:analyze($text as xs:string, $segments as item()*, $ancestors as array(*),
                             $lookahead as xs:integer*) as element(analyze-string-result) {
    <analyze-string-result>{
        for $segment in $segments
        return if ($segment instance of map(*)) then std:match($text,$segment,$ancestors,$lookahead)
               else <non-match>{$segment}</non-match>
    }</analyze-string-result>
};

declare function std:compiled($fields as map(*)) as fn:compiled-regex-record { $fields };
