let $prices := /catalog/row/@price ! xs:double(.),
    $units := /catalog/row/@units ! xs:integer(.)
return (count($prices), sum($prices), min($prices), max($prices),
        count($units), sum($units), min($units), max($units))
