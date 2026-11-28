---
title: fn:deep-equal
outline: [2, 3]
---

# fn:deep-equal

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> This function assesses whether two sequences are deep-equal to each other. To be deep-equal, they must contain items that are pairwise deep-equal; and for two items to be deep-equal, they must either be atomic items that compare equal, or nodes of the same kind, with the same name, whose children are deep-equal, or maps with matching entries, or arrays with matching members, or other function items that are equivalent.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-deep-equal)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-deep-equal)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:deep-equal(
  $input1 as item()*,
  $input2 as item()*,
  $options as (xs:string | map(*))? := {}
) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-deep-equal`): 578 passed, 5 failed, 0 errors, 4 not run
- **The specification's examples:** 22 passed, 0 failed, 0 not run here
