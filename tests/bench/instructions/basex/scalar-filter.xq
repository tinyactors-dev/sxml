let $selected := filter(1 to 100000, fn($x) { ($x * 13 + 7) mod 997 lt 200 })
return (count($selected), sum($selected))
