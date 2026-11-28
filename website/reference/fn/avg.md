---
title: fn:avg
outline: [2, 3]
---

# fn:avg

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the average of the values in the input sequence `$values`, that is, the sum of the values divided by the number of values.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-avg)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-avg)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:avg($values as xs:anyAtomicType*) as xs:anyAtomicType?
```

## Conformance

- **W3C QT4 test suite** (`fn-avg`): 242 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here
