---
title: fn:index-where
outline: [2, 3]
---

# fn:index-where

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the positions in an input sequence of items that match a supplied predicate.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-index-where)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-index-where)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:index-where(
  $input as item()*,
  $predicate as fn($item as item(), $pos as xs:integer) as xs:boolean?
) as xs:integer*
```

## Conformance

- **W3C QT4 test suite** (`fn-index-where`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here
