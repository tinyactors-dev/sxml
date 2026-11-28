---
title: fn:data
outline: [2, 3]
---

# fn:data

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the result of atomizing a sequence. This process flattens arrays, and replaces nodes by their typed values.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-data)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-data)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:data($input as item()* := .) as xs:anyAtomicType*
```

## Conformance

- **W3C QT4 test suite** (`fn-data`): 70 passed, 0 failed, 0 errors, 3 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here
