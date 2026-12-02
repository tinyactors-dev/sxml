let $r := 1 to 1000000000
return (
  count($r[. * 3 + 1 <= 900000001]),
  every($r, fn($x) { $x * 3 + 1 >= 4 }),
  some $x in reverse($r) satisfies 2 * $x = 1000000000,
  count($r[. * 2 + 1 = 999999999])
)
