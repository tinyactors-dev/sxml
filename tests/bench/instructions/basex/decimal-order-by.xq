let $pool := for $i in 1 to 1009
             let $v := (($i * 1193) mod 2017) - 1008
             return $v * (10.0, 0.00017, 47.003, 0.32, 0.00000032)[$i mod 5 + 1]
for $i in 1 to 50000
stable order by $pool[($i * 691) mod 1009 + 1] descending, $i mod 7 ascending
return $i
