module namespace std = "urn:sxml:compiler:standard:conditional-content";

(: XSLT 4.0 sections 8.5.1 and 8.5.2. Flattening is only an emptiness
   test. A retained array is returned with its original member boundaries. :)
declare %private function std:empty-item($item as item(), $deemed as xs:boolean) as xs:boolean {
    typeswitch ($item)
      case document-node() return empty($item/child::node())
      case element() return $deemed and empty($item/child::node())
      case text() return string($item) eq ''
      case attribute() return $deemed and string($item) eq ''
      case namespace-node() return $deemed and string($item) eq ''
      case comment() return $deemed and string($item) eq ''
      case processing-instruction() return $deemed and string($item) eq ''
      case map(*) return $deemed and map:size($item) eq 0
      case xs:string return string($item) eq ''
      case xs:untypedAtomic return string($item) eq ''
      case xs:anyURI return string($item) eq ''
      case xs:base64Binary return string($item) eq ''
      case xs:hexBinary return string($item) eq ''
      default return false()
};

declare function std:vacuous($values as item()*) as xs:boolean {
    every $item in array:flatten($values) satisfies std:empty-item($item, false())
};

declare function std:remove-deemed-empty($values as item()*) as item()* {
    for $value in $values
    where some $item in array:flatten($value) satisfies not(std:empty-item($item, true()))
    return $value
};
