import module namespace parse = "urn:sxml:c-bootstrap:parse" at "parse.xqm";
import module namespace pipeline = "urn:sxml:c-bootstrap:pipeline" at "pipeline.xqm";

declare variable $source as xs:string external;

pipeline:emit($source, parse:grammar(), unparsed-text("emit.xsl"))
