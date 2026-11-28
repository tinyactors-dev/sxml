---
title: fn:csv-to-xml
outline: [2, 3]
---

# fn:csv-to-xml

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Parses CSV data supplied as a string, returning the results as an XML document, as described by .
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-csv-to-xml)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on CSV Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-csv-to-xml)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:csv-to-xml($value as xs:string?, $options as map(*)? := {}) as document-node(fn:csv)?
```

## Conformance

- **W3C QT4 test suite** (`fn-csv-to-xml`): 70 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here
