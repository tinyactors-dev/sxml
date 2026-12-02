let $people := /site/people/person
return (count($people), count($people/attribute::*),
        count($people/attribute::id), count($people/child::name),
        count($people/child::node()))
