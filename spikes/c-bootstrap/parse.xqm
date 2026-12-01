module namespace local = "urn:sxml:c-bootstrap:parse";

declare namespace ixml = "http://invisiblexml.org/NS";

declare function local:lex($source as xs:string, $reserved as map(*),
                           $types as xs:string*) as xs:string {
  let $typedefs := map:merge($types ! map:entry(., true()))
  return replace($source,
    '"(?:[^"\\]|\\.)*"|''(?:[^''\\]|\\.)*''|[A-Za-z_][A-Za-z_0-9]*|<<=|>>=|->|\+\+|--|&amp;&amp;|\|\||[=!&lt;&gt;+*/%\^&amp;|\-]=|&lt;&lt;|&gt;&gt;',
    function($token, $groups) {
      if (map:contains($reserved, string($token))) then "§" || $token
      else if (map:contains($typedefs, string($token))) then "¤" || $token
      else $token
    })
};

declare function local:typedefs($unit as element(translation-unit), $declared as xs:string*) as xs:string* {
  let $types := ($declared, $unit//typedef ! string((@name, function-pointer/@name)[1]))
  let $ordinary-names := $unit//*[self::declaration or self::parameter or self::global or
    self::tentative or self::global-reference or self::function or self::prototype or self::enumerator]
      ! string((@name, function-pointer/@name)[1])
  return distinct-values($types[. ne "" and not(. = $ordinary-names)])
};

declare function local:grammar() as function(*) {
  invisible-xml(unparsed-text("c.ixml"))
};

declare function local:parse($source as xs:string, $parser as function(*)) as document-node() {
  local:parse($source, $parser, ())
};

declare function local:parse($source as xs:string, $parser as function(*),
                             $declared as xs:string*) as document-node() {
  (: Mark keywords before grammar parsing. Match quoted literals as a unit so
     their spelling is available unchanged for C escape decoding. :)
  let $keywords := tokenize(
    "typedef extern static const volatile restrict char void signed unsigned short int long _Bool float double struct union enum __extension__ __attribute__ __aligned__ __alignof__ __restrict __asm__ __builtin_offsetof inline __inline __inline__ return switch case default sizeof _Alignof _Static_assert while if else break continue for do goto",
    " "
  )
  let $text := unparsed-text($source)
  let $compound-tokens := tokenize("<<= >>= -> ++ -- &amp;&amp; || == != &lt;= &gt;= += -= *= /= %= ^= &amp;= |= &lt;&lt; &gt;&gt;", " ")
  let $reserved := map:merge(($keywords, $compound-tokens) ! map:entry(., true()))
  let $first := $parser(local:lex($text, $reserved, ()))
  let $tree :=
    if ($first/*/@ixml:state = "ambiguous") then
      (: Preserve the ordinary-name namespace. A name with an object or
         enumerator declaration may be shadowed and needs scoped parsing. :)
      $parser(local:lex($text, $reserved, local:typedefs($first/translation-unit, $declared)))
    else $first
  return
    if ($tree/*/@ixml:state = "ambiguous") then
      error(xs:QName("C_AMBIGUOUS"), "C grammar remains ambiguous after the unshadowed typedefs were marked")
    else if ($tree/*/@ixml:state) then
      error(xs:QName("C_PARSE"), serialize($tree))
    else
      $tree
};
