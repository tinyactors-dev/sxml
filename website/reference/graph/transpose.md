---
title: graph:transpose
outline: [2, 3]
---

# graph:transpose

<span class="ref-badge ref-complete">Complete</span>

Reverses every directed edge in an adjacency map, returning a map whose keys include every source and sink vertex.

- **Defined by:** [sxml: graph analysis](https://sxml.tinyactors.dev/book/graph.html) (an sxml extension)
- **Namespace:** `urn:sxml:graph`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
graph:transpose($graph as map(*)) as map(*)
```

## When to use it

Use it to build predecessor maps from a control-flow graph, reverse a call graph to find callers, compute post-dominators with `graph:dominators`, or run backward dataflow with `graph:fixpoint`.

## Examples

### Reversing a call graph

```xquery
graph:transpose({ "main": ("parse", "emit"), "parse": "lex" })
```

sxml prints:

```text
{"main":(),"parse":"main","emit":"main","lex":"parse"}
```

## Notes

- Every edge `u -> v` becomes `v -> u`. Sources with no incoming edges remain keys mapped to `()`, and implicit sinks become keys mapped to their predecessors.
- Adjacency values may be sequences or single arrays of atomic vertex keys. In a stylesheet, declare `xmlns:graph="urn:sxml:graph"`.

## Conformance


## See also

[graph:dominators](/reference/graph/dominators), [graph:fixpoint](/reference/graph/fixpoint), [graph:reachable](/reference/graph/reachable)
