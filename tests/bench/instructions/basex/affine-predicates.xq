(sum((1 to 1000000)[. * 13 + 7 le 6500007]),
 every(1 to 1000000, fn($x) { $x * 11 + 2 ge 13 }),
 count(filter(reverse(1 to 1000000), fn($x, $p) { $x * 2 + $p gt 1600000 })))
