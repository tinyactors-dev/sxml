let $people := /site/people
let $names := $people/person/name
return (count($names), string($names[1]), string($names[last()]))
