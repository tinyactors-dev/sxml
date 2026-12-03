declare namespace b = "urn:books";
declare namespace k = "urn:keys";
declare variable $catalog as document-node() external;

let $known := $catalog/b:shelf/b:book/@k:code ! fn:string(.)
for $request in $catalog/b:shelf//b:request
let $wanted := fn:string($request/@k:code)
where $known = $wanted
return $wanted
