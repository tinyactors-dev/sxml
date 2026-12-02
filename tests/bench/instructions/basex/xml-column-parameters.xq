declare function local:scores($rows, $rate as xs:integer, $minimum as xs:integer) {
    let $values := for $row in $rows return xs:integer($row/@score) * $rate,
        $selected := $rows[xs:integer(@score) * $rate gt $minimum]
    return (count($values), sum($values), count($selected),
            string(head($selected)/@id), string($selected[last()]/@id),
            some $row in $rows satisfies xs:integer($row/@score) * $rate gt 12000)
};
local:scores(/catalog/person, 3, 3000)
