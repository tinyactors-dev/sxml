---
title: fn:all-different
outline: [2, 3]
---

# fn:all-different

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `true` if no two items in a supplied sequence are .
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-all-different)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-all-different)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:all-different(
  $values as xs:anyAtomicType*,
  $collation as xs:string? := fn:default-collation()
) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-all-different`): 35 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 2 not run here
