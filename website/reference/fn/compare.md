---
title: fn:compare
outline: [2, 3]
---

# fn:compare

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `-1`, `0`, or `1`, depending on whether the first value is less than, equal to, or greater than the second value.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-compare)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-compare)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:compare(
  $value1 as xs:anyAtomicType?,
  $value2 as xs:anyAtomicType?,
  $collation as xs:string? := fn:default-collation()
) as xs:integer?
```

## Conformance

- **W3C QT4 test suite** (`fn-compare`, `op-anyURI-equal`, `op-anyURI-greater-than`, `op-anyURI-less-than`, `op-string-equal`, `op-string-greater-than`, `op-string-less-than`): 308 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 25 passed, 0 failed, 1 not run here
