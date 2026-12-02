let $rows := /catalog/row
return (sum($rows ! count(attribute::*)),
        sum($rows ! count(attribute::price)),
        sum($rows ! count(attribute::missing)))
