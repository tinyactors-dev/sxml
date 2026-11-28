---
title: fn:matching-segments
outline: [2, 3]
---

# fn:matching-segments

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Applies a regular expression (with flags) to an input string, returning details of all the matches that were found.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-matching-segments)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-matching-segments)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:matching-segments(
  $value as xs:string?,
  $pattern as xs:string,
  $flags as xs:string? := ""
) as fn:matching-segment-record*
```

## Conformance

- **W3C QT4 test suite** (`fn-matching-segments`): 39 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 12 passed, 0 failed, 0 not run here
