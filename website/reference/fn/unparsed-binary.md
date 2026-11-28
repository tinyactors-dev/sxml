---
title: fn:unparsed-binary
outline: [2, 3]
---

# fn:unparsed-binary

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> The `fn:unparsed-binary` function reads an external resource (for example, a file) and returns its contents in binary.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unparsed-binary)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unparsed-binary)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:unparsed-binary($source as xs:string?) as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`fn-unparsed-binary`): 21 passed, 0 failed, 0 errors, 0 not run
