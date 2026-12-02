let $records := (1 to 40000) ! map{'subtotal': . * 3, 'fees': . mod 17}
return sum($records ! (?subtotal + ?fees))
