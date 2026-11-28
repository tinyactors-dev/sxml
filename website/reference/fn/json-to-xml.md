---
title: fn:json-to-xml
outline: [2, 3]
---

# fn:json-to-xml

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Parses a string supplied in the form of a JSON text, returning the results in the form of an XML document node.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-json-to-xml)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JSON Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-json-to-xml)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:json-to-xml($value as xs:string?, $options as map(*)? := {}) as document-node(fn:*)?
```

## Conformance

- **W3C QT4 test suite** (`fn-json-to-xml`): 97 passed, 1 failed, 0 errors, 6 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
