---
title: fn:element-with-id
outline: [2, 3]
---

# fn:element-with-id

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the sequence of element nodes that have an `ID` value matching the value of one or more of the `IDREF` values supplied in `$values`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-element-with-id)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Identifying nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-element-with-id)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:element-with-id($values as xs:string*, $node as xnode() := .) as element()*
```

## Conformance

- **W3C QT4 test suite** (`fn-element-with-id`): 5 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here
