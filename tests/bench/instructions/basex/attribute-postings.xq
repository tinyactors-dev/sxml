let $groups := /site/group[1501 to 1900]
return sum(for $group in $groups
           return count($group/descendant::row[@flag = "ready"]))
