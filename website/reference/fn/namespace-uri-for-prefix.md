---
title: fn:namespace-uri-for-prefix
outline: [2, 3]
---

# fn:namespace-uri-for-prefix

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the namespace URI of one of the in-scope namespaces for `$element`, identified by its namespace prefix.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-namespace-uri-for-prefix)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-namespace-uri-for-prefix)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:namespace-uri-for-prefix($value as (xs:NCName | enum(''))?, $element as element()) as xs:anyURI?
```

## Conformance

- **W3C QT4 test suite** (`fn-namespace-uri-for-prefix`): 30 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
