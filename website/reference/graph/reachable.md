---
title: graph:reachable
outline: [2, 3]
---

# graph:reachable

<span class="ref-badge ref-complete">Complete</span>

Returns every vertex reachable from one or more root vertices in a directed adjacency map, in deterministic traversal order.

- **Defined by:** [sxml: graph analysis](https://sxml.tinyactors.dev/book/graph.html) (an sxml extension)
- **Namespace:** `urn:sxml:graph`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
graph:reachable(
  $graph as map(*),
  $roots as xs:anyAtomicType*,
  $options as map(*)?
) as xs:anyAtomicType*
```

## When to use it

Use it for dead-code elimination from entry points, reverse-postorder basic block scheduling (`order: "rpo"`), postorder traversal (`order: "postorder"`), or strict transitive closure (`include-roots: false()`).

## Examples

### Reachable functions in reverse postorder

```xquery
graph:reachable({ "entry": ("then", "else"), "then": "merge", "else": "merge", "dead": "merge" }, "entry", { "order": "rpo" })
```

sxml prints:

```text
"entry"
"else"
"then"
"merge"
```

### Excluding the starting roots

```xquery
graph:reachable({ "a": "b", "b": "c" }, "a", { "include-roots": false() })
```

sxml prints:

```text
"b"
"c"
```

## Notes

- The `order` option accepts `"bfs"` (the default), `"preorder"`, `"postorder"`, and `"rpo"`. The `include-roots` option defaults to `true()`.
- A root absent from the graph is treated as an isolated vertex with out-degree zero.

## Conformance


## See also

[graph:topological-sort](/reference/graph/topological-sort), [graph:shortest-path](/reference/graph/shortest-path), [graph:transpose](/reference/graph/transpose)
