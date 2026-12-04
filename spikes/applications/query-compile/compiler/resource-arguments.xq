(: A zero byte terminates each argument regardless of whitespace in the URI or path. :)
string(bin:join(
  for $r in /application/interface/resource
  for $arg in (string($r/@uri),file:path-to-native(string($r/@source)))
  return (bin:encode-string($arg),xs:hexBinary('00'))))
