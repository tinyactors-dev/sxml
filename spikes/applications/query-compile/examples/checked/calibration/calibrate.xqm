module namespace sensor = "urn:example:sensor";

declare function sensor:calibrate(
  $raw as xs:float,
  $offset as xs:float,
  $scale as xs:double
) as xs:double {
  ($raw - $offset) * $scale
};
