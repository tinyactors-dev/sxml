---
title: fn:path
outline: [2, 3]
---

# fn:path

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a path expression that can be used to select the supplied node relative to the root of its containing document.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-path)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-path)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:path($node as node()? := ., $options as map(*)? := {}) as xs:string?
```

## Conformance

- **W3C QT4 test suite** (`fn-path`): 64 passed, 0 failed, 0 errors, 3 not run
- **The specification's examples:** 21 passed, 0 failed, 0 not run here
