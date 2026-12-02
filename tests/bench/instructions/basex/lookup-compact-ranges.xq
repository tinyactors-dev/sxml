let $store := map{'values': 1 to 800000},
    $array := [1 to 800000]
return (count($store?values), count($array?1))
