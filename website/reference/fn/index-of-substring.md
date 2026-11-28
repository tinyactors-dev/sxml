---
title: fn:index-of-substring
outline: [2, 3]
---

# fn:index-of-substring

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the positions of all occurrences of `$substring` in `$value`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-index-of-substring)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-index-of-substring)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:index-of-substring($value as xs:string?, $substring as xs:string?) as xs:integer*
```

## Conformance

- **W3C QT4 test suite** (`fn-index-of-substring`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here
