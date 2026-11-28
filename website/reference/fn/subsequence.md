---
title: fn:subsequence
outline: [2, 3]
---

# fn:subsequence

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the contiguous sequence of items in `$input` beginning at the position indicated by `$start` and continuing for the number of items indicated by `$length`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-subsequence)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-subsequence)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:subsequence(
  $input as item()*,
  $start as xs:numeric,
  $length as xs:numeric? := ()
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-subsequence`): 122 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
