---
title: fn:take-while
outline: [2, 3]
---

# fn:take-while

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns items from the input sequence prior to the first one that fails to match a supplied predicate.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-take-while)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-take-while)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:take-while(
  $input as item()*,
  $predicate as fn($item as item(), $pos as xs:integer) as xs:boolean?
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-take-while`): 18 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here
