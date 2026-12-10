---
title: graph:topological-sort
outline: [2, 3]
---

# graph:topological-sort

<span class="ref-badge ref-complete">Complete</span>

Orders the vertices of an acyclic directed graph so that `u` precedes `v` for every edge `u -> v`, raising `graph:cycle` if any cycle exists.

- **Defined by:** [sxml: graph analysis](https://sxml.tinyactors.dev/book/graph.html) (an sxml extension)
- **Namespace:** `urn:sxml:graph`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
graph:topological-sort($graph as map(*)) as xs:anyAtomicType*
```

## When to use it

Use it to schedule compiler passes, order struct or type definitions without cycles, or check that a dependency graph is acyclic. Ties break deterministically by input vertex order.

## Examples

### Ordering a dependency DAG

```xquery
graph:topological-sort({ "lex": "parse", "parse": ("check", "lower"), "check": "emit", "lower": "emit" })
```

sxml prints:

```text
"lex"
"parse"
"check"
"lower"
"emit"
```

### A cycle raises graph:cycle

```xquery
graph:topological-sort({ "a": "b", "b": "a" })
```

raises `err:cycle`.

## Notes

- Every edge `u -> v` places `u` before `v`. When edges point from dependent to dependency, pass `graph:transpose($g)` or reverse the result.
- For graphs that may contain cycles, such as recursive call graphs, use `graph:scc`.

## Conformance


## See also

[graph:scc](/reference/graph/scc), [graph:transpose](/reference/graph/transpose), [graph:reachable](/reference/graph/reachable)
