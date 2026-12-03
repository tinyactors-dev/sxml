declare function local:row($n as xnode()) as array(*) {
  local:row($n,false())
};
declare function local:row($n as xnode(), $attributes as xs:boolean) as array(*) {
  let $kind := typeswitch ($n)
    case document-node() return 0
    case element() return 1
    case attribute() return 2
    case text() return 3
    case comment() return 4
    case processing-instruction() return 5
    case namespace-node() return 6
    default return error()
  let $children := if ($kind eq 0) then ($n/child::node() ! local:row(.,$attributes))
                   else if ($kind eq 1) then (
                     for $p in in-scope-prefixes($n) return
                         [6,$p,"",string(namespace-uri-for-prefix($p,$n)),"",[]],
                     ($n/@*, $n/child::node()) ! local:row(.,$attributes))
                   else ()
  let $row := [$kind,local-name($n),string(namespace-uri($n)),string($n),
          string(prefix-from-QName(node-name($n))),array{ $children }]
  return if ($attributes and $kind eq 2) then
    let $plain := attribute {node-name($n)} {string($n)}
    return array:append($row,
        (if (node-name($n) eq xs:QName('xml:id') or
             not(deep-equal($n,$plain,map{'id-property':true()}))) then 1 else 0) +
        (if (not(deep-equal($n,$plain,map{'idrefs-property':true()}))) then 2 else 0))
    else $row
};
