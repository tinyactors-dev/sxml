---
title: fn:for-each
outline: [2, 3]
---

# fn:for-each

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Applies the function item `$action` to every item from the sequence *$input* in turn, returning the concatenation of the resulting sequences in order.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-for-each)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-for-each)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:for-each(
  $input as item()*,
  $action as fn($item as item(), $pos as xs:integer) as item()*
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-for-each`): 21 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
