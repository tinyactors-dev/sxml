---
title: fn:contains-subsequence
outline: [2, 3]
---

# fn:contains-subsequence

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Determines whether one sequence contains another as a contiguous subsequence, using a supplied callback function to compare items.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-contains-subsequence)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-contains-subsequence)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:contains-subsequence(
  $input as item()*,
  $subsequence as item()*,
  $compare as (fn($item1 as item(), $item2 as item()) as xs:boolean?)? := fn:deep-equal#2
) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-contains-subsequence`): 32 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 12 passed, 0 failed, 0 not run here
