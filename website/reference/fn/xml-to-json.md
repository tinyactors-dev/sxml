---
title: fn:xml-to-json
outline: [2, 3]
---

# fn:xml-to-json

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Converts an XML tree, whose format corresponds to the XML representation of JSON defined in this specification, into a string conforming to the JSON grammar.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-xml-to-json)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JSON Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-xml-to-json)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:xml-to-json($node as xnode()?, $options as map(*)? := {}) as xs:string?
```

## Conformance

- **W3C QT4 test suite** (`fn-xml-to-json`): 163 passed, 1 failed, 0 errors, 6 not run
- **Declared type:** parameter $node: the specification declares xnode()?, sxml node()?
