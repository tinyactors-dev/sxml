---
title: fn:json-doc
outline: [2, 3]
---

# fn:json-doc

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Reads an external resource containing JSON, and returns the result of parsing the resource as JSON.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-json-doc)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JSON Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-json-doc)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:json-doc($source as xs:string?, $options as map(*)? := {}) as item()?
```

## Conformance

- **W3C QT4 test suite** (`fn-json-doc`): 77 passed, 0 failed, 0 errors, 4 not run
