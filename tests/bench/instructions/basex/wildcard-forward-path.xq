let $people := /site/people
let $names := $people/*/name
let $attributes := $people/*/@*
return (count($names), string($names[1]), string($names[last()]),
        count($attributes), string($attributes[1]), string($attributes[last()]),
        string($people/*[last()]/@id))
