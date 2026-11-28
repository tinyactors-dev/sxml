---
title: fn:ends-with
outline: [2, 3]
---

# fn:ends-with

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `true` if the string `$value` contains `$substring` as a trailing substring, taking collations into account.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-ends-with)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions based on substring matching](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-ends-with)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:ends-with(
  $value as xs:string?,
  $substring as xs:string?,
  $collation as xs:string? := fn:default-collation()
) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-ends-with`): 70 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here
