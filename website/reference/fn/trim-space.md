---
title: fn:trim-space
outline: [2, 3]
---

# fn:trim-space

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `$value` with leading and/or trailing whitespace removed.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-trim-space)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-trim-space)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:trim-space(
  $value as xs:anyAtomicType? := fn:string(.),
  $options as map(*)? := {}
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-trim-space`): 37 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here
