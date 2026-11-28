---
title: fn:parse-ietf-date
outline: [2, 3]
---

# fn:parse-ietf-date

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Parses a string containing the date and time in IETF format, returning the corresponding `xs:dateTime` value.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-ietf-date)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Parsing dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-ietf-date)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-ietf-date($value as xs:string?) as xs:dateTime?
```

## Conformance

- **W3C QT4 test suite** (`fn-parse-ietf-date`): 105 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here
