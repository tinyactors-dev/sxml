---
title: fn:every
outline: [2, 3]
---

# fn:every

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `true` if every item in the input sequence matches a supplied predicate.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-every)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-every)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:every(
  $input as item()*,
  $predicate as (fn($item as item(), $pos as xs:integer) as xs:boolean?)? := fn:boolean#1
) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-every`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here
