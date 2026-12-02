let $values := (-500000 to 499999) ! ((. * 104729 + 1) mod 31),
    $unique := distinct-values($values)
return (count($unique), head($unique), $unique[last()], sum($unique),
        all-equal($values), all-different($values))
