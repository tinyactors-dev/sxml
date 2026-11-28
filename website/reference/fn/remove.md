---
title: fn:remove
outline: [2, 3]
---

# fn:remove

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a new sequence containing all the items of `$input` except those at specified positions.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-remove)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-remove)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:remove($input as item()*, $positions as xs:integer*) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-remove`): 62 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here
