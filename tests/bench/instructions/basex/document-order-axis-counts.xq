let $sample := /site/people/person[15701 to 16000]
return (sum($sample ! count(preceding::person)),
        sum($sample/@id ! count(following::person)),
        sum($sample/name ! count(preceding::node())),
        sum($sample ! count(following::*)))
