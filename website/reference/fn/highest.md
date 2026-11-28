---
title: fn:highest
outline: [2, 3]
---

# fn:highest

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a value that is greater than or equal to every other value appearing in the input sequence.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-highest)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-highest)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:highest(
  $input as item()*,
  $collation as xs:string? := fn:default-collation(),
  $key as (fn($item as item()) as xs:anyAtomicType*)? := fn:data#1
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-highest`): 36 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 1 not run here
