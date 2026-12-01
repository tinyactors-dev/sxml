declare function local:gcd($a, $b) {
  if ($b eq 0) then $a else local:gcd($b, $a mod $b)
};
sum(for $i in 1 to 10000 return local:gcd(2 * $i + 1, 196418))
