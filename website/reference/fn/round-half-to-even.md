---
title: fn:round-half-to-even
outline: [2, 3]
---

# fn:round-half-to-even

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Rounds a value to a specified number of decimal places, rounding to make the last digit even if two such values are equally near.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-round-half-to-even)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on numeric values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-round-half-to-even)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:round-half-to-even($value as xs:numeric?, $precision as xs:integer? := 0) as xs:numeric?
```

## Conformance

- **W3C QT4 test suite** (`fn-round-half-to-even`): 145 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here
