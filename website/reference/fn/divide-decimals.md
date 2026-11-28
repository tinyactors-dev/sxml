---
title: fn:divide-decimals
outline: [2, 3]
---

# fn:divide-decimals

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Divides one `xs:decimal` by another to a defined precision, returning both the quotient and the remainder.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-divide-decimals)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Decimal division](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-divide-decimals)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:divide-decimals(
  $value as xs:decimal,
  $divisor as xs:decimal,
  $precision as xs:integer? := 0
) as fn:division-record
```

## Conformance

- **W3C QT4 test suite** (`fn-divide-decimals`): 21 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here
