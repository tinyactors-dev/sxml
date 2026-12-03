declare variable $source as xs:string external;
declare variable $bindings as map(*) external;

(: Keep positions and named nodes in the visible tree, with text at the leaves. :)
declare function local:display-tree($node as element()) as element() {
  element { node-name($node) } {
    $node/@*,
    if ($node/*) then $node/* ! local:display-tree(.)
    else text { string($node) }
  }
};

let $tree := tree-sitter:parse($source, "typescript", {
  "positions": true(), "highlights": false(), "injections": false()
})
let $plan :=
  <change-plan>{
    for $callee in $tree//call_expression/member_expression[@field = "function"]
    let $property := $callee/*[@field = "property"][string(.) = "track"]
    where exists($property)
    let $key := string($property/@line) || ":" || string($property/@column)
    let $binding := $bindings($key)
    return <candidate line="{$property/@line}" column="{$property/@column}"
                      action="{if ($binding?safe) then 'rename' else 'skip'}">{
      if (exists($binding)) then (
        attribute start { $binding?start },
        attribute end { $binding?end }
      ) else (),
      <callee>{string($callee)}</callee>,
      <evidence>{
        if ($binding?safe) then
          "TypeScript resolves the receiver to namespace import " ||
          $binding?receiver || " from @example/telemetry at line " || $binding?bindingLine || "."
        else if (exists($binding)) then $binding?reason
        else "No supported binding proof for this call."
      }</evidence>,
      if ($binding?safe) then <replace old="track" new="record"/> else ()
    }</candidate>
  }</change-plan>
return map {
  "tree": serialize(local:display-tree($tree/*), map { "method": "xml", "indent": true() }),
  "invalid": exists($tree//(ERROR | *[@missing = "true"])),
  "plan": serialize($plan, map { "method": "xml", "indent": true() }),
  "candidates": array {
    for $entry in $plan/candidate
    return map {
      "line": xs:integer($entry/@line),
      "column": xs:integer($entry/@column),
      "start": $entry/@start ! xs:integer(.),
      "end": $entry/@end ! xs:integer(.),
      "action": string($entry/@action),
      "callee": string($entry/callee),
      "evidence": string($entry/evidence),
      "replacement": string($entry/replace/@new)
    }
  }
}
