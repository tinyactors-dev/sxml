---
title: fn:sort-by
outline: [2, 3]
---

# fn:sort-by

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Sorts a supplied sequence, based on the value of a number of sort keys supplied as functions.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-sort-by)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-sort-by)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:sort-by($input as item()*, $keys as fn:sort-key-record*) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-sort-by`): 66 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 3 not run here
- **Declared type:** parameter $keys: the specification declares fn:sort-key-record*, sxml map(*)*
