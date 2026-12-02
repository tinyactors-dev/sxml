(sum((1 to 100000) ! ((. * 13 + 7) mod 997)),
 sum(for $item at $position in reverse(1 to 100000)
     return ($item * 13 + $position) mod 997))
