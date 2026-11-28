---
title: fn:resolve-QName
outline: [2, 3]
---

# fn:resolve-QName

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns an `xs:QName` value (that is, an expanded-QName) by taking an `xs:string` that has the lexical form of an `xs:QName` (a string in the form `"prefix:local-name"` or `"local-name"`) and resolving it using the in-scope namespaces for a given element.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-resolve-QName)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions to create a QName](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-resolve-QName)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:resolve-QName($value as xs:string?, $element as element()) as xs:QName?
```

## Conformance

- **W3C QT4 test suite** (`fn-resolve-QName`): 27 passed, 0 failed, 0 errors, 4 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
