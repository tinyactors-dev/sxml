let $double := (1 to 100000) ! (xs:double(.) div 257e0),
    $float := (1 to 100000) ! (xs:float(.) div xs:float(257))
return (sum($double), avg($double), sum($float), avg($float))
