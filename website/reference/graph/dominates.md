---
title: graph:dominates
outline: [2, 3]
---

# graph:dominates

<span class="ref-badge ref-complete">Complete</span>

Returns true if vertex `$a` dominates vertex `$b` according to an immediate-dominator map or a `graph:dominators` result.

- **Defined by:** [sxml: graph analysis](https://sxml.tinyactors.dev/book/graph.html) (an sxml extension)
- **Namespace:** `urn:sxml:graph`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
graph:dominates(
  $idom as map(*),
  $a as xs:anyAtomicType,
  $b as xs:anyAtomicType
) as xs:boolean
```

## When to use it

Use it to detect natural-loop back-edges (`graph:dominates($dom, $target, $source)`), check dominance before code motion, or guard SSA use-def checks.

## Examples

### Checking dominance on a loop CFG

```xquery
let $dom := graph:dominators({ "entry": "head", "head": ("body", "exit"), "body": "head" }, "entry")
return (graph:dominates($dom, "head", "body"), graph:dominates($dom, "body", "exit"))
```

sxml prints:

```text
true()
false()
```

## Notes

- Dominance is reflexive for reachable vertices (`graph:dominates($dom, $v, $v)` is `true()`). Unreachable vertices are dominated by nothing.

## Conformance


## See also

[graph:dominators](/reference/graph/dominators), [graph:transpose](/reference/graph/transpose)
