---
title: fn:environment-variable
outline: [2, 3]
---

# fn:environment-variable

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the value of a system environment variable, if it exists.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-environment-variable)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-environment-variable)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:environment-variable($name as xs:string) as xs:string?
```

## Conformance

- **W3C QT4 test suite** (`fn-environment-variable`): 12 passed, 0 failed, 0 errors, 0 not run
