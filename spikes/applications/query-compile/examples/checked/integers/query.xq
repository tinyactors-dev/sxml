declare variable $s as array(*) external;

let $a := xs:integer($s(1))
let $b := xs:integer($s(2))
return ($a + $b, $a - $b, $a * $b, $a idiv $b, $a mod $b, -$a, $a lt $b) ! string(.)
