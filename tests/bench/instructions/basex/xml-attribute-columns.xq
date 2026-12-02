let $rows := /catalog/person,
    $scores := for $row in $rows return xs:integer($row/@score) + xs:integer($row/@section) * 1024,
    $filtered := $rows[xs:integer(@score) + xs:integer(@section) * 1024 gt 5000]
return (count($scores), sum($scores), count($filtered),
        string(head($filtered)/@id), string($filtered[last()]/@id),
        some $row in $rows satisfies xs:integer($row/@score) + xs:integer($row/@section) * 1024 gt 20000)
