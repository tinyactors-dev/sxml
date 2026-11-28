---
title: fn:filter
outline: [2, 3]
---

# fn:filter

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns those items from the sequence `$input` for which the supplied function `$predicate` returns `true`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-filter)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-filter)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:filter(
  $input as item()*,
  $predicate as fn($item as item(), $pos as xs:integer) as xs:boolean?
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-filter`): 37 passed, 0 failed, 0 errors, 11 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
