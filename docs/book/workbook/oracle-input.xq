declare namespace m = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
declare variable $interface as xs:string external;
declare variable $workbook as xs:string external;
declare variable $scenario as xs:string external;

let $values := parse-json($scenario)
let $fields := doc($interface)/interface/input
let $defined := doc($workbook)/m:workbook/m:definedNames/m:definedName
return
  for $key in map:keys($values)
  let $name := $fields[@key = $key]/@name
  let $address := translate(substring-after($defined[@name = $name], "!"), "$", "")
  return replace value of node /m:worksheet/m:sheetData/m:row/m:c[@r = $address]/m:v with $values($key)
