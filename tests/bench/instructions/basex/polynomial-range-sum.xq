let $input := -600000 to 600000
return sum($input ! (
  let $shifted := . + 3
  return $shifted * $shifted - 9 * . + 12
))
