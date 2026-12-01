import module namespace parse = "urn:sxml:c-bootstrap:parse" at "parse.xqm";

declare variable $source as xs:string external;

parse:parse($source, parse:grammar())
