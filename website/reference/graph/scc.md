---
title: graph:scc
outline: [2, 3]
---

# graph:scc

<span class="ref-badge ref-complete">Complete</span>

Partitions a directed graph into strongly connected components, returned as a sequence of non-empty arrays in topological order of the condensation DAG.

- **Defined by:** [sxml: graph analysis](https://sxml.tinyactors.dev/book/graph.html) (an sxml extension)
- **Namespace:** `urn:sxml:graph`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
graph:scc($graph as map(*)) as array(xs:anyAtomicType+)*
```

## When to use it

Use it to detect mutual recursion in a call graph, group strongly connected type definitions, or drive bottom-up inlining and summary passes with `fn:reverse(graph:scc($calls))`.

## Examples

### Finding mutually recursive functions

```xquery
graph:scc({ "main": "even", "even": "odd", "odd": ("even", "print") })
```

sxml prints:

```text
["main"]
["even","odd"]
["print"]
```

## Notes

- When an edge `u -> v` crosses components, `u`'s component precedes `v`'s, matching `graph:topological-sort`.
- A size-1 component `[$v]` is self-recursive when `$v = $graph($v)`.

## Conformance


## See also

[graph:topological-sort](/reference/graph/topological-sort), [graph:shortest-path](/reference/graph/shortest-path), [graph:transpose](/reference/graph/transpose)
