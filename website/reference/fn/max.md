---
title: fn:max
outline: [2, 3]
---

# fn:max

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a value that is greater than or equal to every other value appearing in the input sequence.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-max)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-max)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:max(
  $values as xs:anyAtomicType*,
  $collation as xs:string? := fn:default-collation()
) as xs:anyAtomicType?
```

## Conformance

- **W3C QT4 test suite** (`fn-max`): 216 passed, 0 failed, 0 errors, 16 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here
