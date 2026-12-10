---
title: graph:dominators
outline: [2, 3]
---

# graph:dominators

<span class="ref-badge ref-complete">Complete</span>

Computes Lengauer-Tarjan immediate dominators, the dominator tree, dominance frontiers, and reverse postorder from an entry vertex.

- **Defined by:** [sxml: graph analysis](https://sxml.tinyactors.dev/book/graph.html) (an sxml extension)
- **Namespace:** `urn:sxml:graph`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
graph:dominators($graph as map(*), $entry as xs:anyAtomicType) as map(xs:string, item()*)
```

## When to use it

Use it to place SSA phi nodes (via `frontiers`), walk the dominator tree during SSA renaming (via `children`), or detect natural loops together with `graph:dominates`.

## Examples

### Dominators and frontiers of a diamond CFG

```xquery
let $dom := graph:dominators({ "entry": ("then", "else"), "then": "merge", "else": "merge", "merge": () }, "entry")
return { "idom": $dom?idom, "frontiers": $dom?frontiers }
```

sxml prints:

```text
{"idom":{"entry":(),"else":"entry","then":"entry","merge":"entry"},"frontiers":{"entry":(),"else":"merge","then":"merge","merge":()}}
```

## Notes

- The result is a pure-data map with four entries: `idom` (`$entry` mapped to `()`), `children`, `frontiers`, and `rpo`. Vertices unreachable from `$entry` are omitted.
- Compute post-dominators by calling `graph:dominators(graph:transpose($cfg), $exit)`.

## Conformance


## See also

[graph:dominates](/reference/graph/dominates), [graph:transpose](/reference/graph/transpose), [graph:fixpoint](/reference/graph/fixpoint)
