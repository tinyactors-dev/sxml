---
title: fn:op
outline: [2, 3]
---

# fn:op

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a function whose effect is to apply a supplied binary operator to two arguments.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-op)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Dynamic evaluation](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-op)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:op($operator as xs:string) as fn(item()*, item()*) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-op`): 35 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
