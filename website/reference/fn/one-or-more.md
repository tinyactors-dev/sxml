---
title: fn:one-or-more
outline: [2, 3]
---

# fn:one-or-more

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `$input` if it contains one or more items. Otherwise, raises an error.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-one-or-more)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Asserting cardinality](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-one-or-more)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:one-or-more($input as item()*) as item()+
```

## Conformance

- **W3C QT4 test suite** (`fn-one-or-more`): 56 passed, 0 failed, 0 errors, 0 not run
