---
title: fn:innermost
outline: [2, 3]
---

# fn:innermost

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns every GNode within the input sequence that is not an ancestor of another member of the input sequence; the GNodes are returned in document order with duplicates eliminated.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-innermost)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on sequences of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-innermost)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:innermost($nodes as node()*) as node()*
```

## Conformance

- **W3C QT4 test suite** (`fn-innermost`): 58 passed, 0 failed, 0 errors, 6 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
