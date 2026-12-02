let $nodes := /descendant::n
return (sum($nodes ! count(descendant::*)),
        sum($nodes ! count(descendant::node())),
        sum($nodes ! count(descendant::n)))
