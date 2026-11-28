---
title: fn:xsd-validator
outline: [2, 3]
---

# fn:xsd-validator

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Given an XSD schema, delivers a function item that can be invoked to validate a document, element, or attribute node against this schema.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-xsd-validator)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on XML Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-xsd-validator)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:xsd-validator($options as map(*)? := {}) as fn((document-node(*) | element() | attribute())?) as fn:validation-result-record?
```

## Conformance

- **W3C QT4 test suite** (`fn-xsd-validator`): 73 passed, 3 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
