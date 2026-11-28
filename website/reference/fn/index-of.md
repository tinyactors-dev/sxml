---
title: fn:index-of
outline: [2, 3]
---

# fn:index-of

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a sequence of positive integers giving the positions within the sequence `$input` of items that are to `$target`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-index-of)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-index-of)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:index-of(
  $input as xs:anyAtomicType*,
  $target as xs:anyAtomicType,
  $collation as xs:string? := fn:default-collation()
) as xs:integer*
```

## Conformance

- **W3C QT4 test suite** (`fn-index-of`): 61 passed, 0 failed, 0 errors, 7 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here
