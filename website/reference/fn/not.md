---
title: fn:not
outline: [2, 3]
---

# fn:not

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `true` if the effective boolean value of `$input` is `false`, or `false` if it is `true`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-not)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on Boolean values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-not)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:not($input as item()*) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-not`): 83 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here
