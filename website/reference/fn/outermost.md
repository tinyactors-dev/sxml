---
title: fn:outermost
outline: [2, 3]
---

# fn:outermost

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns every GNode within the input sequence that has no ancestor that is itself a member of the input sequence; the nodes are returned in document order with duplicates eliminated.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-outermost)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on sequences of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-outermost)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:outermost($nodes as node()*) as node()*
```

## Conformance

- **W3C QT4 test suite** (`fn-outermost`): 55 passed, 0 failed, 0 errors, 7 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
