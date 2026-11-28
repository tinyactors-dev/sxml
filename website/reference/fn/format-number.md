---
title: fn:format-number
outline: [2, 3]
---

# fn:format-number

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a string containing a number formatted according to a given picture string and decimal format.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-number)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Formatting numbers](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-number)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:format-number(
  $value as xs:numeric?,
  $picture as xs:string,
  $options as (xs:string | map(*))? := {}
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-format-number`, `prod-DecimalFormatDecl`): 347 passed, 1 failed, 0 errors, 7 not run
- **The specification's examples:** 8 passed, 0 failed, 7 not run here
