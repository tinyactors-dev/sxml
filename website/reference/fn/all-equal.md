---
title: fn:all-equal
outline: [2, 3]
---

# fn:all-equal

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `true` if all items in a supplied sequence (after atomization) are .
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-all-equal)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-all-equal)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:all-equal(
  $values as xs:anyAtomicType*,
  $collation as xs:string? := fn:default-collation()
) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-all-equal`): 35 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 2 not run here
