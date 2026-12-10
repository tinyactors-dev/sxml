---
title: graph:fixpoint
outline: [2, 3]
---

# graph:fixpoint

<span class="ref-badge ref-complete">Complete</span>

Runs a priority-worklist iterative fixpoint over a directed graph until every vertex value stabilizes, returning the converged map.

- **Defined by:** [sxml: graph analysis](https://sxml.tinyactors.dev/book/graph.html) (an sxml extension)
- **Namespace:** `urn:sxml:graph`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
graph:fixpoint(
  $graph as map(*),
  $initial as map(*),
  $step as fn(xs:anyAtomicType, item()*, map(*)) as item()*,
  $options as map(*)?
) as map(*)
```

## When to use it

Use it for forward and backward dataflow analyses (reaching definitions, liveness via `graph:transpose`, constant propagation, type or purity summaries). Dirty vertices run in RPO/topological priority order so acyclic graphs converge in one pass.

## Examples

### Propagating reachability sets around a loop

```xquery
let $cfg := { "entry": "loop", "loop": ("body", "exit"), "body": "loop" }
let $gen := { "entry": "x", "body": "y" }
return graph:fixpoint(
  $cfg,
  {},
  fn($vertex, $current, $inputs) {
    distinct-values(($gen($vertex), $inputs?*)) => sort()
  }
)
```

sxml prints:

```text
{"entry":"x","loop":("x","y"),"body":("x","y"),"exit":("x","y")}
```

## Notes

- The step function receives `($vertex, $current, $inputs)` where `$inputs` is a map `{ $pred: $state($pred) }` for every edge `$pred -> $vertex`. Whenever the new value differs from `$current`, every successor in `$graph($vertex)` is re-enqueued.
- Options: `equal` (custom equality function `fn(item()*, item()*) as xs:boolean`, default `fn:deep-equal`), `seeds` (initial worklist vertices), and `max-iterations` (raises `graph:limit-exceeded` if exceeded).

## Conformance


## See also

[graph:transpose](/reference/graph/transpose), [graph:dominators](/reference/graph/dominators), [fn:while-do](/reference/fn/while-do)
