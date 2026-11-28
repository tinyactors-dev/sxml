---
title: fn:html-doc
outline: [2, 3]
---

# fn:html-doc

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Reads an external resource containing HTML, and returns the result of parsing the resource as HTML.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-html-doc)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on HTML Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-html-doc)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:html-doc($source as xs:string?, $options as map(*)? := {}) as document-node(*:html)?
```

## Conformance

- **W3C QT4 test suite** (`fn-html-doc`): 9 passed, 1 failed, 0 errors, 0 not run
