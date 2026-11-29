(: F&O 4.0, Updating nodes. The evaluator keeps the traversal and user
   callbacks on its own stack. The native bridge supplies keyed JNode roots. :)
declare construction preserve;
declare copy-namespaces preserve, no-inherit;

declare function local:bad($message as xs:string) {
  error(#err:FOUP0004, $message)
};

declare function local:operand($operand as item()*, $node as node()) as item()* {
  if ($operand instance of fn(*) and not($operand instance of (map(*) | array(*)))) then (
    let $callback as fn(node()) as item()* := $operand
    return $callback($node)
  ) else ( $operand )
};

declare function local:shape($node as jnode()) as xs:string {
  let $value := jvalue($node)
  return
    if ($value instance of map(*)) then ( 'map' )
    else if ($value instance of array(*)) then ( 'array' )
    else if (exists($node/child::node())) then ( 'sequence' )
    else ( 'leaf' )
};

declare function local:contributions($operand as item()*, $position as xs:string)
    as node()* {
  for $item in $operand
  let $nodes :=
    typeswitch ($item)
    case map(*) return jtree($item)/child::node()
    case array(*) return jtree($item)/child::node()
    case document-node() return $item/child::node()
    case jnode() return
      if (empty($item/parent::node()) and empty(jkey($item))) then ( $item/child::node() )
      else ( $item )
    case node() return $item
    default return local:bad('An insertion or replacement operand must contain nodes, maps, or arrays')
  return
    for $node in $nodes
    let $valid :=
      if ($position eq 'attribute') then ( $node instance of attribute() )
      else if ($position eq 'xml-child') then (
        $node instance of (element() | text() | comment() | processing-instruction())
      ) else if ($node instance of jnode()) then (
        let $parent := $node/parent::jnode()
        return
          if (empty($parent)) then ( $position ne 'map' or exists(jkey($node)) )
          else if ($position eq 'sequence') then ( local:shape($parent) ne 'map' )
          else ( local:shape($parent) eq $position )
      ) else ( false() )
    return
      if ($valid) then ( $node )
      else ( local:bad('A contributed node cannot occupy the selected position') )
};

declare function local:prefix($name as xs:QName) as xs:string {
  string(prefix-from-QName($name))
};

declare function local:fresh-prefix($used as xs:string*, $index as xs:integer)
    as xs:string {
  let $prefix := concat('ns', $index)
  return
    if ($prefix = $used) then ( local:fresh-prefix($used, $index + 1) )
    else ( $prefix )
};

declare function local:fix-attributes($attributes as attribute()*, $bindings as map(*),
                                      $used as xs:string*) as attribute()* {
  if (empty($attributes)) then ( () )
  else (
    let $attribute := head($attributes)
    let $name := node-name($attribute)
    let $prefix := local:prefix($name)
    let $uri := string(namespace-uri-from-QName($name))
    let $conflict := $uri ne '' and ($prefix eq '' or
      (map:contains($bindings, $prefix) and $bindings($prefix) ne $uri))
    let $fixed := if ($conflict) then ( local:fresh-prefix($used, 1) ) else ( $prefix )
    return (
      if ($conflict) then (
        fn:_sxml-update-attribute-prefix($attribute, $fixed)
      ) else ( $attribute ),
      local:fix-attributes(tail($attributes),
        if ($uri ne '') then ( map:put($bindings, $fixed, $uri) ) else ( $bindings ),
        ($used, $fixed))
    )
  )
};

declare function local:element($original as element(), $name as xs:QName,
                               $attributes as attribute()*, $children as node()*)
    as element() {
  let $prefix := local:prefix($name)
  let $uri := string(namespace-uri-from-QName($name))
  let $bindings := map:merge(
    for $p in in-scope-prefixes($original)
    where $p ne $prefix
    return map:entry($p, string(namespace-uri-for-prefix($p, $original)))
  )
  let $fixed := local:fix-attributes(
    $attributes, map:put($bindings, $prefix, $uri),
    (map:keys($bindings), $prefix, $attributes ! local:prefix(node-name(.))))
  return
    if (count(distinct-values($attributes ! node-name(.))) ne count($attributes)) then (
      local:bad('An element would have duplicate attribute names')
    ) else (
      try {
        element { $name } {
          for $p in map:keys($bindings)
          return namespace { $p } { $bindings($p) },
          $fixed, $children
        }
      } catch err:XQDY0074 | err:XQDY0096 | err:XQDY0102 | err:XQDY0101 {
        local:bad('An invalid element name or namespace binding was supplied')
      }
    )
};

declare function local:xml-rename($name as item()*) as xs:QName {
  if ($name instance of xs:QName) then ( $name )
  else ( error(#err:XPTY0004, 'An XML rename requires exactly one QName') )
};

declare function local:change-xml($node as node(), $actions as map(*), $rename as item()*,
                                  $value as item()*) as node() {
  let $has-rename := map:contains($actions, 'rename')
  let $has-value := map:contains($actions, 'replace-value')
  let $name := if ($has-rename) then ( local:xml-rename($rename) ) else ( node-name($node) )
  let $text := if ($has-value) then ( string-join(data($value) ! string(.), ' ') ) else ( string($node) )
  return
    typeswitch ($node)
    case element() return local:element($node, $name, $node/@*,
      if ($has-value) then ( if ($text ne '') then ( text { $text } ) else () ) else ( $node/child::node() ))
    case attribute() return
      try { attribute { $name } { $text } }
      catch err:XQDY0044 | err:XQDY0074 | err:XQDY0096 {
        local:bad('An invalid attribute name was supplied')
      }
    case processing-instruction() return
      if (exists(namespace-uri-from-QName($name)[. ne '']) or
          lower-case(local-name-from-QName($name)) eq 'xml' or contains($text, '?>')) then (
        local:bad('An invalid processing instruction name or value was supplied')
      ) else (
        (: A computed PI trims leading whitespace; an update preserves it. :)
        copy $instruction := processing-instruction { local-name-from-QName($name) } { '' }
        modify replace value of node $instruction with $text
        return $instruction
      )
    default return
      if ($has-rename) then (
        local:bad('This XML node cannot be renamed')
      ) else if ($node instance of text()) then ( text { $text } )
      else if ($node instance of comment()) then (
        if (contains($text, '--') or ends-with($text, '-')) then (
          local:bad('An invalid comment value was supplied')
        ) else ( comment { $text } )
      ) else ( $node )
};

declare function local:change-json($node as jnode(), $position as xs:string,
                                   $actions as map(*), $rename as item()*,
                                   $value as item()*) as jnode() {
  let $key :=
    if (not(map:contains($actions, 'rename'))) then ( jkey($node) )
    else if (not($rename instance of xs:anyAtomicType)) then (
      error(#err:XPTY0004, 'A JNode rename requires exactly one atomic key')
    ) else if ($position ne 'map') then ( local:bad('Only a map entry can be renamed') )
    else ( $rename )
  return fn:_sxml-update-keyed-root($key,
    if (map:contains($actions, 'replace-value')) then ( $value ) else ( jvalue($node) ))
};

declare function local:apply($node as node(), $position as xs:string, $actions as map(*))
    as node()* {
  let $before := local:operand($actions('insert-before'), $node)
  let $after := local:operand($actions('insert-after'), $node)
  return (
    local:contributions($before, $position),
    if (map:contains($actions, 'delete')) then (
      if (exists(local:operand($actions('delete'), $node))) then (
        local:bad('The delete operand must be empty')
      ) else ()
    ) else if (map:contains($actions, 'replace')) then (
      local:contributions(local:operand($actions('replace'), $node), $position)
    ) else if (map:contains($actions, 'rename') or map:contains($actions, 'replace-value')) then (
      let $rename := local:operand($actions('rename'), $node)
      let $value := local:operand($actions('replace-value'), $node)
      return
        if ($node instance of jnode()) then ( local:change-json($node, $position, $actions, $rename, $value) )
        else ( local:change-xml($node, $actions, $rename, $value) )
    ) else ( $node ),
    local:contributions($after, $position)
  )
};

declare function local:rebuild-json($node as jnode(), $selected as node()*, $actions as map(*))
    as jnode() {
  let $shape := local:shape($node)
  let $children := local:process-children($node, $shape, $selected, $actions)
  let $value :=
    if ($shape eq 'map') then (
      try {
        map:merge($children ! map:entry(jkey(.), jvalue(.)), { 'duplicates': 'reject' })
      } catch err:FOJS0003 { local:bad('A map would have duplicate keys') }
    ) else if ($shape eq 'array') then (
      array:join($children ! [ jvalue(.) ])
    ) else if ($shape eq 'sequence') then ( $children ! jvalue(.) )
    else ( jvalue($node) )
  return fn:_sxml-update-keyed-root(jkey($node), $value)
};

declare function local:process-children($node as node(), $position as xs:string,
                                        $selected as node()*, $actions as map(*))
    as node()* {
  for $child in (if ($position eq 'attribute') then ( $node/@* ) else ( $node/child::node() ))
  let $targets := $selected intersect (
    $child/descendant-or-self::node() | $child/descendant-or-self::element()/@*)
  return
    if (empty($targets)) then ( $child )
    else ( local:process($child, $position, $targets, $actions) )
};

declare function local:process($node as node(), $position as xs:string,
                               $selected as node()*, $actions as map(*)) as node()* {
  let $copy :=
    typeswitch ($node)
    case jnode() return local:rebuild-json($node, $selected, $actions)
    case element() return local:element($node, node-name($node),
      local:process-children($node, 'attribute', $selected, $actions),
      local:process-children($node, 'xml-child', $selected, $actions))
    case document-node() return document {
      local:process-children($node, 'xml-child', $selected, $actions)
    }
    default return copy $detached := $node modify () return $detached
  return
    if (exists($node intersect $selected)) then ( local:apply($copy, $position, $actions) )
    else ( $copy )
};

fn($value as (node() | map(*) | array(*)), $select as fn(node()) as node()*,
   $actions as map(*)) as (node() | map(*) | array(*)) {
  let $delete := map:contains($actions, 'delete')
  let $replace := map:contains($actions, 'replace')
  let $change := map:contains($actions, 'rename') or map:contains($actions, 'replace-value')
  return
    if (map:size($actions) eq 0 or ($delete and $replace) or (($delete or $replace) and $change)) then (
      local:bad('The action map is empty or contains incompatible actions')
    ) else (
      let $origin := if ($value instance of node()) then ( $value ) else ( jtree($value) )
      let $selected := $select($origin)
      let $reachable := $origin/descendant::node() | $origin/descendant-or-self::element()/@*
      return
        if (exists($selected except $reachable)) then (
          error(#err:FOUP0003, 'A selected node is outside the child and attribute axes of the supplied subtree')
        ) else (
          let $result :=
            if (exists($selected)) then ( local:process($origin, '', $selected, $actions) )
            else if ($origin instance of jnode()) then ( fn:_sxml-update-keyed-root(jkey($origin), jvalue($origin)) )
            else ( copy $detached := $origin modify () return $detached )
          return if ($value instance of node()) then ( $result ) else ( jvalue($result) )
        )
    )
}
