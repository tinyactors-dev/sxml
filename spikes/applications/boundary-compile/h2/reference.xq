import module namespace layout="urn:example:be-layout" at "layout.xqm";
declare variable $case external;
let $data := json-doc($case)
let $result := layout:read(doc("../../h2-parser/wire.xml")/wire/record[@name="frame"], $data?input?* ! xs:integer(.))
return serialize(if ($result?tag eq "need-more") then $result
  else map{"tag":"ready","val":map{"kind":$result?val?type, "flags":$result?val?flags,
       "length":$result?val?length, "stream":$result?val?stream}}, map{"method":"json"})
