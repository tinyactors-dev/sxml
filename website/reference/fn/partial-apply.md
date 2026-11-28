---
title: fn:partial-apply
outline: [2, 3]
---

# fn:partial-apply

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Performs partial application of a function item by binding values to selected arguments.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-partial-apply)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-partial-apply)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:partial-apply($function as fn(*), $arguments as map(xs:integer, item()*)) as fn(*)
```

## Conformance

- **W3C QT4 test suite** (`fn-partial-apply`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here
