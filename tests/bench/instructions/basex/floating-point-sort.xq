let $numbers := (1 to 50000) ! (xs:double((. * 19391) mod 49999) div 17e0)
return sum(sort($numbers))
