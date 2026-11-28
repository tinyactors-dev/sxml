---
title: fn:number
outline: [2, 3]
---

# fn:number

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the value indicated by `$value` or, if `$value` is not specified, the context value after atomization, converted to an `xs:double`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-number)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Parsing numbers](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-number)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:number($value as xs:anyAtomicType? := .) as xs:double
```

## Conformance

- **W3C QT4 test suite** (`fn-number`): 74 passed, 0 failed, 0 errors, 6 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here
