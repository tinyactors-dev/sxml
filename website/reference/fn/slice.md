---
title: fn:slice
outline: [2, 3]
---

# fn:slice

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a sequence containing selected items from a supplied input sequence based on their position.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-slice)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-slice)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:slice(
  $input as item()*,
  $start as xs:integer? := 0,
  $end as xs:integer? := 0,
  $step as xs:integer? := 0
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-slice`): 104 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 24 passed, 0 failed, 0 not run here
