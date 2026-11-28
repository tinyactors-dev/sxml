---
title: fn:fold-left
outline: [2, 3]
---

# fn:fold-left

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Processes the supplied sequence from left to right, applying the supplied function repeatedly to each item in turn, together with an accumulated result value.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-fold-left)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-fold-left)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:fold-left(
  $input as item()*,
  $init as item()*,
  $action as fn($acc as item()*, $item as item()) as item()*
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-fold-left`): 31 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here
