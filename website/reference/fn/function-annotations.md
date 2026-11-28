---
title: fn:function-annotations
outline: [2, 3]
---

# fn:function-annotations

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the annotations of the function item.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-function-annotations)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing function items](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-function-annotations)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:function-annotations($function as fn(*)) as map(xs:QName, xs:anyAtomicType*)*
```

## Conformance

- **W3C QT4 test suite** (`fn-function-annotations`): 23 passed, 0 failed, 0 errors, 2 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
