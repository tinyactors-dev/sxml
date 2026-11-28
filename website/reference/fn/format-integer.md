---
title: fn:format-integer
outline: [2, 3]
---

# fn:format-integer

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Formats an integer according to a given picture string, using the conventions of a given natural language if specified.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-integer)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Formatting integers](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-integer)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:format-integer(
  $value as xs:integer?,
  $picture as xs:string,
  $language as xs:string? := ()
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-format-integer`): 102 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 20 not run here
