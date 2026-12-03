declare variable $grammar external;
declare variable $source external;
let $parse := invisible-xml(unparsed-text($grammar), map{"fail-on-error":true()})
let $tree := $parse(unparsed-text($source))
return if ($tree//@Q{http://invisiblexml.org/NS}state) then error((), "Ambiguous iXML input") else $tree
