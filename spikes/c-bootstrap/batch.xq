import module namespace parse = "urn:sxml:c-bootstrap:parse" at "parse.xqm";
import module namespace pipeline = "urn:sxml:c-bootstrap:pipeline" at "pipeline.xqm";

declare variable $sources as xs:string external;

let $parser := parse:grammar()
let $stylesheet := unparsed-text("emit.xsl")
return string-join(
  for $source in unparsed-text-lines($sources)
  return pipeline:emit($source, $parser, $stylesheet),
  ";; next translation unit"
)
