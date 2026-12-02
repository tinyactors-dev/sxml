let $original := (1 to 4000) ! (. * . mod 8191),
    $shuffled := (1 to 4000) !
      (let $position := (. * 1597 mod 4000) + 1
       return $position * $position mod 8191)
return deep-equal($original, $shuffled, map{'ordered': false()})
