declare namespace ixml = "http://invisiblexml.org/NS";
declare variable $source as xs:string external;

let $tree := invisible-xml(unparsed-text("c.ixml"))(unparsed-text($source))
return
  if ($tree/*/@ixml:state) then
    error(xs:QName("C_PARSE"), serialize($tree))
  else
    $tree
