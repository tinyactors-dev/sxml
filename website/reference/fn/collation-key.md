---
title: fn:collation-key
outline: [2, 3]
---

# fn:collation-key

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Given a string value and a collation, generates an internal value called a collation key, with the property that the matching and ordering of collation keys reflects the matching and ordering of strings under the specified collation.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-collation-key)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison of strings](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-collation-key)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:collation-key(
  $value as xs:string,
  $collation as xs:string? := fn:default-collation()
) as xs:base64Binary
```

## Conformance

- **W3C QT4 test suite** (`fn-collation-key`): 37 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
