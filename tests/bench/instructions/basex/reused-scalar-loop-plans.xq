let $source := (1 to 136) ! ((. * .) mod 1039)
return sum(for $offset in 1 to 5000
           return sum($source ! (((. + $offset) mod 31) * 13 - 7)))
