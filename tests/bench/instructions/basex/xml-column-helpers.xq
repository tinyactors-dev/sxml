declare function local:bonus($score as xs:integer, $rate as xs:integer) as xs:integer {
    if ($score gt 0) then $score * $rate else $score + 9
};
declare function local:convert($score as xs:integer, $rate as xs:integer) as xs:integer {
    local:bonus($score, $rate) + 1
};
declare function local:beyond($value as xs:integer, $minimum as xs:integer) as xs:boolean {
    $value gt $minimum
};
declare function local:catalog($rows, $rate as xs:integer, $minimum as xs:integer) {
    let $values := for $row in $rows return local:convert(xs:integer($row/@score), $rate),
        $selected := $rows[local:beyond(local:convert(xs:integer(@score), $rate), $minimum)]
    return (count($values), sum($values), count($selected),
            string(head($selected)/@id), string($selected[last()]/@id))
};
local:catalog(/catalog/person, 3, 2100)
