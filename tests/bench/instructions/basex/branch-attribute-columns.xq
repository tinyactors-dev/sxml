let $rows := /catalog/person,
    $values := for $row in $rows return
        if (xs:integer($row/@section) lt 3)
        then 2 * xs:integer($row/@score) + 1
        else 1 - xs:integer($row/@score),
    $selected := $rows[xs:integer(@section) lt 3 and xs:integer(@score) gt 3000]
return (count($values), sum($values), count($selected),
        string(head($selected)/@id), string($selected[last()]/@id))
