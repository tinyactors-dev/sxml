---
title: fn:contains-token
outline: [2, 3]
---

# fn:contains-token

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Determines whether or not any of the supplied strings, when tokenized at whitespace boundaries, contains the supplied token, under the rules of the supplied collation.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-contains-token)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison of strings](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-contains-token)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:contains-token(
  $value as xs:string*,
  $token as xs:string,
  $collation as xs:string? := fn:default-collation()
) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-contains-token`): 48 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
