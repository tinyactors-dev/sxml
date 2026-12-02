let $fields := /site/people/person/*,
    $attributes := $fields/@*,
    $details := /site/regions/descendant::*
return (count($fields treat as element()*), count($attributes treat as attribute()*),
        count($details treat as element()*))
