let $ids := /site/people/person/@id
return (count($ids), string($ids[1]), string($ids[last()]))
