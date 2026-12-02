let $source := (1 to 100000) ! (xs:double((. * 8191) mod 100003) div 73e0),
    $weighted := $source ! ((. * 0.75e0 + 13e0) - (. div 19e0))
return (sum($weighted), min($weighted), max($weighted), $weighted[73000])
