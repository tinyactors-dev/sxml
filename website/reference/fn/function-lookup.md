---
title: fn:function-lookup
outline: [2, 3]
---

# fn:function-lookup

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a function item having a given name and arity, if there is one.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-function-lookup)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing function items](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-function-lookup)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:function-lookup($name as xs:QName, $arity as xs:integer) as fn(*)?
```

## Conformance

- **W3C QT4 test suite** (`fn-function-lookup`): 677 passed, 0 failed, 0 errors, 7 not run
- **The specification's examples:** 1 passed, 0 failed, 2 not run here
