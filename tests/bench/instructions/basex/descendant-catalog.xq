let $people := /site/people
return (count($people/descendant::person), count($people/descendant::name),
        count($people/descendant::address), count($people/descendant::phone))
