let $sections := /descendant::section
return count($sections/descendant::item)
