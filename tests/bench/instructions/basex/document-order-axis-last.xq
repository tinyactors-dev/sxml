let $sample := /site/people/person[15701 to 15724]
return ($sample ! preceding::person[last()]/@id/string(),
        $sample/@id ! following::person[last()]/@id/string())
