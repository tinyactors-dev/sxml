import module namespace parse = "urn:sxml:c-bootstrap:parse" at "parse.xqm";
import module namespace lower = "urn:sxml:c-bootstrap:lower" at "lower.xqm";

declare variable $state as map(*) external;
declare variable $source as xs:string external;

document { lower:edit($state, parse:parse($source, $state?parser, map:keys($state?edit?scope?types))) }
