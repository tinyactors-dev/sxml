let $rows := /site/people/person,
    $left := $rows[position() le 18000],
    $right := $rows[position() ge 9000],
    $either := $left union $right,
    $both := $left intersect $right,
    $only := $left except $right
return (count($either), count($both), count($only),
        string($both[1]/@id), string($either[last()]/@id),
        $only[last()] is $rows[8999])
