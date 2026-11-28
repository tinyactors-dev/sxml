---
title: fn:string-join
outline: [2, 3]
---

# fn:string-join

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a string created by concatenating the items in a sequence, with a defined separator between adjacent items.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-string-join)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-string-join)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:string-join($values as xs:anyAtomicType*, $separator as xs:string? := "") as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-string-join`): 45 passed, 0 failed, 0 errors, 3 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here
