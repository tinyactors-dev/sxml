sum(for-each(1 to 100000, fn($value, $position) {
  ($value * 13 + $position) mod 1000003
}))
