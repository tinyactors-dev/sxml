---
title: fn:format-dateTime
outline: [2, 3]
---

# fn:format-dateTime

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a string containing an `xs:dateTime` value formatted for display.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-dateTime)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Formatting dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:format-dateTime(
  $value as xs:dateTime?,
  $picture as xs:string,
  $language as xs:string? := (),
  $calendar as xs:string? := (),
  $place as xs:string? := ()
) as xs:string?
```

## Conformance

- **W3C QT4 test suite** (`fn-format-dateTime`): 93 passed, 0 failed, 0 errors, 1 not run
