for $position in 1 to 50000
let $key := xs:double(($position * 19391) mod 49999) div 17e0
stable order by $key descending, $position ascending
return $position
