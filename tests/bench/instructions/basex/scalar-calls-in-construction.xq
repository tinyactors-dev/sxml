declare function local:score($row as element(person), $rate as xs:integer) as xs:integer {
    let $score := xs:integer($row/@score), $section := xs:integer($row/@section)
    return if ($section gt 3) then $score * $rate else $score + $section
};
<results>{
    for $row in /catalog/person
    return <item id="{$row/@id}" score="{local:score($row, 3)}"/>
}</results>
