let $ids := /site/people/person/@id
return count($ids[. gt "person500" or . eq "person0"])
