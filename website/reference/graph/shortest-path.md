---
title: graph:shortest-path
outline: [2, 3]
---

# graph:shortest-path

<span class="ref-badge ref-complete">Complete</span>

Returns a shortest unweighted vertex path from any start vertex in `$from` to any target vertex in `$to`, or the empty sequence if none exists.

- **Defined by:** [sxml: graph analysis](https://sxml.tinyactors.dev/book/graph.html) (an sxml extension)
- **Namespace:** `urn:sxml:graph`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
graph:shortest-path(
  $graph as map(*),
  $from as xs:anyAtomicType*,
  $to as xs:anyAtomicType*
) as xs:anyAtomicType*
```

## When to use it

Use it to report include chains, call paths from an entry point to a forbidden helper, or minimal cycle witnesses paired with `graph:scc` (`($v, graph:shortest-path($g, $g($v), $v))`).

## Examples

### Finding a shortest call chain

```xquery
graph:shortest-path({ "main": ("init", "run"), "init": "alloc", "run": "step", "step": "alloc" }, "main", "alloc")
```

sxml prints:

```text
"main"
"init"
"alloc"
```

### Unreachable target

```xquery
graph:shortest-path({ "a": "b", "c": "d" }, "a", "d")
```

sxml prints:

```text

```

## Notes

- When `$from` and `$to` share a vertex `$v`, the shortest path is the single-vertex sequence `($v)`.

## Conformance


## See also

[graph:reachable](/reference/graph/reachable), [graph:scc](/reference/graph/scc)
