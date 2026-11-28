---
title: fn:sum
outline: [2, 3]
---

# fn:sum

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a value obtained by adding together the values in `$values`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-sum)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-sum)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:sum(
  $values as xs:anyAtomicType*,
  $zero as xs:anyAtomicType? := 0
) as xs:anyAtomicType?
```

## Conformance

- **W3C QT4 test suite** (`fn-sum`): 229 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here
