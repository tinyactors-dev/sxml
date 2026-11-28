---
title: fn:parse-integer
outline: [2, 3]
---

# fn:parse-integer

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Converts a string to an integer, recognizing any radix in the range 2 to 36.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-integer)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Parsing numbers](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-integer)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-integer($value as xs:string?, $radix as xs:integer? := 10) as xs:integer?
```

## Conformance

- **W3C QT4 test suite** (`fn-parse-integer`): 47 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 11 passed, 0 failed, 0 not run here
