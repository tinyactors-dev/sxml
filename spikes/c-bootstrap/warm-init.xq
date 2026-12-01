import module namespace parse = "urn:sxml:c-bootstrap:parse" at "parse.xqm";
import module namespace lower = "urn:sxml:c-bootstrap:lower" at "lower.xqm";

declare variable $source as xs:string external;
declare variable $function as xs:string external;

let $parser := parse:grammar()
return map:put(lower:prepare(parse:parse($source, $parser), $function), "parser", $parser)
