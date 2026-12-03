module namespace std = "urn:sxml:compiler:standard:windows";

(: Variable order is shared with the checked FLWOR frontend. Each member
   preserves a whole XDM item, including a nested array or function. :)
declare %private function std:bindings($input as item()*, $i as xs:integer) as array(*) {
    [subsequence($input,$i,1), $i, subsequence($input,$i - 1,1), subsequence($input,$i + 1,1)]
};

declare %private function std:first-start($input as item()*, $i as xs:integer, $start as function(*)?) as xs:integer {
    if ($i gt count($input) or empty($start)) then $i
    else let $v := std:bindings($input,$i)
         return if ($start($v?1,$v?2,$v?3,$v?4)) then $i else std:first-start($input,$i + 1,$start)
};

declare %private function std:first-end($input as item()*, $i as xs:integer, $s as array(*), $end as function(*)?) as xs:integer {
    if ($i gt count($input) or empty($end)) then $i
    else let $e := std:bindings($input,$i)
         return if ($end($s?1,$s?2,$s?3,$s?4,$e?1,$e?2,$e?3,$e?4)) then $i
                else std:first-end($input,$i + 1,$s,$end)
};

declare %private function std:windows($input as item()*, $start as function(*)?, $end as function(*)?,
        $kind as xs:integer, $first as xs:integer, $found as array(*)*) as array(*)* {
    if ($first gt count($input)) then $found
    else let $s := std:bindings($input,$first),
             $has-end := $kind ge 2,
             $after := if ($has-end) then std:first-end($input,$first,$s,$end) + 1
                       else std:first-start($input,$first + 1,$start),
             $last := min(($after - 1,count($input))),
             $rows := if ($kind ge 4 and $after - 1 gt count($input)) then $found
                      else ($found, array:join(([subsequence($input,$first,$last - $first + 1)],
                                                $s, std:bindings($input,$last)))),
             $next := if (not($has-end)) then $after
                      else std:first-start($input,if ($kind mod 2 eq 1) then $first + 1 else $after,$start)
         return std:windows($input,$start,$end,$kind,$next,$rows)
};

declare function std:window($input as item()*, $start as function(*)?, $end as function(*)?,
                            $kind as xs:integer) as array(*)* {
    std:windows($input,$start,$end,$kind,std:first-start($input,1,$start),())
};
