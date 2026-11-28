---
title: fn:scan
outline: [2, 3]
---

# fn:scan

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the successive intermediate results of an evaluation of `fn:fold-left`, including the initial value of the accumulator.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-scan)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-scan)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:scan(
  $input as item()*,
  $init as item()*,
  $action as fn($acc as item()*, $item as item(), $pos as xs:integer) as item()*
) as array(item()*)*
```

## Conformance

- **W3C QT4 test suite** (`fn-scan`): 11 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
