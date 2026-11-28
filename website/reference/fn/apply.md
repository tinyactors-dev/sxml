---
title: fn:apply
outline: [2, 3]
---

# fn:apply

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Makes a dynamic call on a function with an argument list supplied in the form of an array.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-apply)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-apply)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:apply($function as fn(*), $arguments as array(*)) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-apply`): 21 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here
