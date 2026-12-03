(: Compile-time patterns. p:hole captures an expression for a later pass.
   The rest of each pattern must match the SXML syntax tree structurally. :)
module namespace pack = "urn:example:pack";
declare variable $pack:syntax := doc("app.xml")/application/syntax;
declare variable $pack:count := invisible-xml(unparsed-text(string($pack:syntax/jobs/@grammar)));
declare function pack:error($code, $word, $offset) as element(diagnostic) {
  <diagnostic code="{$code}" word="{$word}" offset="{$offset}"/>
};
declare function pack:jobs($text as xs:string, $word, $offset) as element() {
  let $digits := $pack:count($text)/count
  return if (empty($digits)) then pack:error(p:hole("syntax-code"), $word, $offset)
         else let $n := xs:integer($digits)
              return if (p:hole("range-test"))
                     then pack:error(p:hole("range-code"), $word, $offset)
                     else <jobs value="{$n}"/>
};
declare function pack:scan($words as xs:string*, $i as xs:integer, $length as xs:integer) as element()* {
  if ($i gt $length) then () else
    let $w := $words[$i]
    let $opt := string($pack:syntax/jobs/@word)
    let $prefix := concat($opt,$pack:syntax/jobs/@separator)
    return p:hole("dispatch")
};
declare function pack:parse($words as xs:string*) as element(events) {
  <events default-jobs="{$pack:syntax/jobs/@default}">{pack:scan($words,1,count($words))}</events>
};
