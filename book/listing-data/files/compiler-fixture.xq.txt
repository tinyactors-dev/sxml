declare namespace m = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
declare variable $case as xs:string external;
let $first := //m:c[@r = "D11"]/m:f
let $next := //m:c[@r = "D12"]/m:f
return
  switch ($case)
  case "shared" return (
    replace node $first with <m:f t="shared" si="7" ref="D11:D12">{string($first)}</m:f>,
    replace node $next with <m:f t="shared" si="7"/>
  )
  case "cycle" return replace value of node $first with "D11"
  case "irregular" return (
    replace value of node //m:c[@r = "D50"]/m:f with "SUM(B49:D49)",
    replace node //m:c[@r = "A50"]/m:v with <m:f>40</m:f>
  )
  case "missing" return replace value of node $first with "ZZ900"
  case "unsupported" return replace value of node $first with "XMATCH(B11,B11:B12)"
  default return error((), "Unexpected compiler fixture " || $case)
