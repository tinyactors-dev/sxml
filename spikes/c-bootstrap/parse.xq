declare namespace ixml = "http://invisiblexml.org/NS";
declare variable $source as xs:string external;

(: Mark keywords before grammar parsing. Match quoted literals as a unit so
   their spelling is available unchanged for C escape decoding. :)
let $keywords := tokenize(
  "typedef extern static const volatile restrict char void signed unsigned short int long _Bool float double struct union enum __extension__ __attribute__ __aligned__ __alignof__ __restrict __asm__ inline __inline __inline__ return switch case default sizeof _Alignof _Static_assert while if else break continue for do goto",
  " "
)
let $tokens := analyze-string(
  unparsed-text($source),
  '"([^"\\]|\\.)*"|''([^''\\]|\\.)*''|[A-Za-z_][A-Za-z_0-9]*|<<=|>>=|->|\+\+|--|&amp;&amp;|\|\||[=!&lt;&gt;+*/%\^&amp;|\-]=|&lt;&lt;|&gt;&gt;'
)
let $compound-tokens := tokenize("<<= >>= -> ++ -- &amp;&amp; || == != &lt;= &gt;= += -= *= /= %= ^= &amp;= |= &lt;&lt; &gt;&gt;", " ")
let $input := string-join(
  for $token in $tokens/*
  return (if ($token/self::*:match and string($token) = ($keywords, $compound-tokens)) then "§" else "") || string($token)
)
let $tree := invisible-xml(unparsed-text("c.ixml"))($input)
return
  if ($tree/*/@ixml:state) then
    error(xs:QName("C_PARSE"), serialize($tree))
  else
    $tree
