<summary>{
  for $order in /orders/order
  let $quantity := xs:integer($order/@quantity)
  let $price := xs:decimal($order/@unit-price)
  where $quantity ge 3
  return <line id="{$order/@id}"
               total="{format-number($quantity * $price, '0.00')}"/>
}</summary>
