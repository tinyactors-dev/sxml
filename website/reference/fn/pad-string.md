---
title: fn:pad-string
outline: [2, 3]
---

# fn:pad-string

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a string created by extending a value to a given length with padding characters.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-pad-string)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-pad-string)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:pad-string(
  $value as xs:anyAtomicType?,
  $length as xs:integer,
  $options as map(*)? := {}
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-pad-string`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here
