---
title: fn:for-each-pair
outline: [2, 3]
---

# fn:for-each-pair

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Applies the function item `$action` to successive pairs of items taken one from `$input1` and one from `$input2`, returning the concatenation of the resulting sequences in order.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-for-each-pair)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-for-each-pair)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:for-each-pair(
  $input1 as item()*,
  $input2 as item()*,
  $action as fn($item1 as item(), $item2 as item(), $pos as xs:integer) as item()*
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-for-each-pair`): 48 passed, 0 failed, 0 errors, 7 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
