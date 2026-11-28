---
title: fn:available-environment-variables
outline: [2, 3]
---

# fn:available-environment-variables

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a list of environment variable names that are suitable for passing to `fn:environment-variable`, as a (possibly empty) sequence of strings.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-available-environment-variables)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-available-environment-variables)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:available-environment-variables() as xs:string*
```

## Conformance

- **W3C QT4 test suite** (`fn-available-environment-variables`): 11 passed, 0 failed, 0 errors, 0 not run
