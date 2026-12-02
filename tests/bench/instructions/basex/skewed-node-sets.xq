let $rows := /site/people/person
return sum(for $index in 20300 to 20600
           let $one := $rows[$index]
           return count($rows intersect $one) + count($one except $rows))
