---
title: fn:normalize-space
outline: [2, 3]
---

# fn:normalize-space

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `$value` with leading and trailing whitespace removed, and sequences of internal whitespace reduced to a single space character.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-normalize-space)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-normalize-space)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:normalize-space($value as xs:anyAtomicType? := fn:string(.)) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-normalize-space`): 46 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
