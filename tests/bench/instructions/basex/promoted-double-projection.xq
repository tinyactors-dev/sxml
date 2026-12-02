let $source := (1 to 100000) ! (xs:double((. * 8191) mod 100003) div 73e0),
    $weighted := $source ! ((. * 0.75 + 13) - (. div 19))
return (sum($weighted), min($weighted), max($weighted), $weighted[73000])
