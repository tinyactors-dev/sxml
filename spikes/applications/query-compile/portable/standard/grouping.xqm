module namespace std = "urn:sxml:compiler:standard:grouping";

(: The checked stylesheet supplies [population item, atomized keys or
   pattern match]. Keep the original first key for current-grouping-key(). :)
declare %private function std:equal($left as xs:anyAtomicType*, $right as xs:anyAtomicType*,
                                     $collation as xs:string, $implicit-zone as xs:boolean) as xs:boolean {
    count($left) eq count($right) and
    (every $i in 1 to count($left) satisfies
        let $a := $left[$i], $b := $right[$i]
        return if ($a instance of (xs:string | xs:anyURI | xs:untypedAtomic) and
                   $b instance of (xs:string | xs:anyURI | xs:untypedAtomic))
               then compare(string($a),string($b),$collation) eq 0
               else if ($implicit-zone) then deep-equal($a,$b) else atomic-equal($a,$b))
};

declare %private function std:by-key($rows as array(*)*, $collation as xs:string) as array(*)* {
    for $row at $i in $rows
    let $key := $row?2
    where not(some $prior in subsequence($rows,1,$i - 1) satisfies std:equal($prior?2,$key,$collation,true()))
    return [for $member in subsequence($rows,$i)
            where std:equal($member?2,$key,$collation,true()) return $member?1, $key]
};

declare function std:for-each-group($pairs as array(*)*, $method as xs:integer,
                                     $collation as xs:string) as array(*)* {
    (: Resolve the supplied URI even for an empty population or only one group. :)
    if (compare('','',$collation) ne 0) then ()
    else if ($method eq 0) then
        std:by-key(for $p in $pairs for $key in $p?2 return [$p?1,$key],$collation)
    else if ($method eq 1) then std:by-key($pairs,$collation)
    else if ($method eq 2 and (some $p in $pairs satisfies count($p?2) ne 1))
         then error(xs:QName('err:XTTE1100'))
    else let $starts := for $p at $i in $pairs
                        where if ($i eq 1) then true()
                              else if ($method eq 4) then $p?2
                              else if ($method eq 5) then $pairs[$i - 1]?2
                              else not(std:equal($pairs[$i - 1]?2,$p?2,$collation,false()))
                        return $i
         for $first at $g in $starts
         let $end := ($starts[$g + 1],count($pairs)+1)[1]
         return [subsequence($pairs,$first,$end - $first)?1,
                 if ($method le 3) then $pairs[$first]?2 else ()]
};

(: The FLWOR frontend packs every visible variable into a tuple. Each key
   column has its own collation. Preserve empty keys and multi-item columns. :)
declare %private function std:tuple-equal($a as array(*), $b as array(*),
        $keys as xs:integer*, $collations as xs:string*) as xs:boolean {
    every $i in 1 to count($keys) satisfies
        std:equal($a($keys[$i]),$b($keys[$i]),$collations[$i],true())
};

declare function std:group-by($rows as array(*)*, $keys as xs:integer*,
                              $collations as xs:string*) as array(*)* {
    for $row at $i in $rows
    where not(some $prior in subsequence($rows,1,$i - 1)
              satisfies std:tuple-equal($row,$prior,$keys,$collations))
    let $group := for $member in subsequence($rows,$i)
                  where std:tuple-equal($row,$member,$keys,$collations) return $member
    return array:join(for $column in 1 to array:size($row)
                      return [if ($column = $keys) then $row($column)
                              else $group ! .($column)])
};
