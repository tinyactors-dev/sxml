declare function local:score($prices as xs:double*, $units as xs:integer*) {
  (count($prices), sum($prices), min($prices), max($prices), sum($units))
};
local:score(/catalog/row/@price, /catalog/row/@units)
