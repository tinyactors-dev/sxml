module namespace pipeline = "urn:sxml:c-bootstrap:pipeline";

import module namespace parse = "urn:sxml:c-bootstrap:parse" at "parse.xqm";
import module namespace lower = "urn:sxml:c-bootstrap:lower" at "lower.xqm";

declare function pipeline:emit($source as xs:string, $parser as function(*),
                                $stylesheet as xs:string) as xs:string {
  transform(map {
    "stylesheet-text": $stylesheet,
    "source-node": document { lower:lower(parse:parse($source, $parser)) },
    "delivery-format": "serialized"
  })?output
};
