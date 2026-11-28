---
title: fn:element-to-map
outline: [2, 3]
---

# fn:element-to-map

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Converts an element node into a map that is suitable for JSON serialization.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-element-to-map)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Converting elements to maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-element-to-map)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:element-to-map(
  $element as (document-node(*) | element())?,
  $options as map(*)? := {}
) as map(xs:string, item()?)?
```

## Conformance

- **W3C QT4 test suite** (`fn-element-to-map`): 220 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here
- **Declared type:** parameter $element: the specification declares (document-node(*) | element())?, sxml node()?
