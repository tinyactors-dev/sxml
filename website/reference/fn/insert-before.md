---
title: fn:insert-before
outline: [2, 3]
---

# fn:insert-before

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a sequence constructed by inserting an item or a sequence of items at a given position within an existing sequence.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-insert-before)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-insert-before)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:insert-before(
  $input as item()*,
  $position as xs:integer,
  $insert as item()*
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-insert-before`): 51 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here
