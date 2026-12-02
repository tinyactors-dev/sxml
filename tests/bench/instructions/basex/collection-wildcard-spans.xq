let $a := array { (1 to 800000) ! (. * 3 + 2) },
    $b := array:join(($a, [0], $a)), $items := $b?*,
    $m := map{'first': 1 to 800000, 'second': 800001 to 1600000}
return (count($items), $items[800001], $items[last()], count($m?*))
