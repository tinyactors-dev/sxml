---
title: fn:jtree
outline: [2, 3]
---

# fn:jtree

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Delivers a root wrapping a supplied value; if the supplied value is a map or array this enables the use of path expressions to navigate a rooted at that map or array.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-jtree)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JNodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-jtree)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:jtree($input as item()*) as jnode(())
```

## Conformance

- **W3C QT4 test suite** (`fn-jtree`): 30 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here
