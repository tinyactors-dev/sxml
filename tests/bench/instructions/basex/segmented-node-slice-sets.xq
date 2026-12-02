let $people := /site/people/person
return for $offset in 1 to 150
let $whole := subsequence($people, $offset, 19600),
    $center := subsequence($people, $offset + 3800, 12000),
    $outer := $whole except $center,
    $window := subsequence($people, $offset + 2300, 15000)
return (count($outer), count($outer intersect $window),
        count($outer union $center), count($outer except $window))
