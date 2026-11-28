---
title: fn:node-type-annotation
outline: [2, 3]
---

# fn:node-type-annotation

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a record containing information about the type annotation of an element or attribute node.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-node-type-annotation)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions returning type information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-node-type-annotation)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:node-type-annotation($node as (element() | attribute())) as fn:schema-type-record
```

## Conformance

- **W3C QT4 test suite** (`fn-node-type-annotation`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 2 not run here
- **Declared type:** parameter $node: the specification declares (element() | attribute()), sxml xnode()
