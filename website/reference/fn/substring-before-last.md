---
title: fn:substring-before-last
outline: [2, 3]
---

# fn:substring-before-last

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the part of `$value` that precedes the last occurrence of `$substring`, taking collations into account.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-substring-before-last)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions based on substring matching](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-substring-before-last)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:substring-before-last(
  $value as xs:string?,
  $substring as xs:string?,
  $collation as xs:string? := fn:default-collation()
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-substring-before-last`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here
