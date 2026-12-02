let $text := string-join((1 to 24) ! "a") || string-join((1 to 24) ! "z")
return (matches($text, '^([a]|[a][a])+[bc][z]*$'),
        matches($text, '^([a]|[a][a])+[yz][z]*$'))
