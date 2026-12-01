fold-left(1 to 100000, 0, fn($acc, $item) {
  ($acc + $item * 13) mod 1000003
})
