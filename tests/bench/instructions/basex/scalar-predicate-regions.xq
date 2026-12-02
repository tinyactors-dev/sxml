let $selected := (1 to 100000)[(. * 13 + 7) mod 997 lt 200]
return (
  count($selected), sum($selected),
  some $x in reverse(1 to 100000) satisfies ($x * 17) mod 100003 eq 102
)
