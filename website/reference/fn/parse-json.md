---
title: fn:parse-json
outline: [2, 3]
---

# fn:parse-json

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Parses input supplied in the form of a JSON text, returning the results typically in the form of a map or array.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-json)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JSON Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-json)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-json($value as xs:string?, $options as map(*)? := {}) as item()?
```

## Conformance

- **W3C QT4 test suite** (`fn-parse-json`): 191 passed, 0 failed, 0 errors, 12 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here
