(every(1 to 100000, fn($x) { $x * 13 lt 1300001 }),
 some(1 to 100000, fn($x, $position) { $x + $position eq 199998 }))
