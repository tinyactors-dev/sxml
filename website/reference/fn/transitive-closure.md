---
title: fn:transitive-closure
outline: [2, 3]
---

# fn:transitive-closure

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns all the GNodes reachable from a given start GNode by applying a supplied function repeatedly.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-transitive-closure)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-transitive-closure)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:transitive-closure($node as node()?, $step as fn($node as node()) as node()*) as node()*
```

## Conformance

- **W3C QT4 test suite** (`fn-transitive-closure`): 11 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
