---
title: fn:substring
outline: [2, 3]
---

# fn:substring

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the part of `$value` beginning at the position indicated by `$start` and continuing for the number of characters indicated by `$length`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-substring)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-substring)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:substring(
  $value as xs:string?,
  $start as xs:numeric,
  $length as xs:numeric? := ()
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-substring`): 74 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 11 passed, 0 failed, 0 not run here
