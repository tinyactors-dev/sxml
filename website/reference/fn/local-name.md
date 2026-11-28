---
title: fn:local-name
outline: [2, 3]
---

# fn:local-name

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the local part of the name of `$node` as an `xs:string` that is either the zero-length string, or has the lexical form of an `xs:NCName`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-local-name)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-local-name)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:local-name($node as xnode()? := .) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-local-name`): 60 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here
