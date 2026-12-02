let $input := (1 to 8000) ! (. * . mod 1),
    $needle := (1 to 513) ! (if (. eq 513) then 1 else 0)
return (contains-subsequence($input, $needle),
        starts-with-subsequence($input, $needle),
        ends-with-subsequence($input, $needle))
