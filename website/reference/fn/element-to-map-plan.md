---
title: fn:element-to-map-plan
outline: [2, 3]
---

# fn:element-to-map-plan

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Analyzes sample data to generate a conversion plan suitable for use by the `element-to-map` function.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-element-to-map-plan)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Converting elements to maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-element-to-map-plan)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:element-to-map-plan($input as (document-node() | element())*) as map( xs:string, ( fn:element-conversion-plan-record | fn:attribute-conversion-plan-record ) )
```

## Conformance

- **W3C QT4 test suite** (`fn-element-to-map-plan`): 21 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
- **Declared type:** parameter $input: the specification declares (document-node() | element())*, sxml node()*
- **Declared type:** result: the specification declares map( xs:string, ( fn:element-conversion-plan-record | fn:attribute-conversion-plan-record ) ), sxml map(xs:string, map(*))
