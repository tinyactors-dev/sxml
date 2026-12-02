let $people := /site/people/person
return for $offset in 1 to 300
let $earlier := subsequence($people, $offset, 18000),
    $later := subsequence($people, $offset + 3000, 18000)
return (count($earlier intersect $later),
        count($earlier union $later),
        count($earlier except $later),
        count($later except $earlier))
