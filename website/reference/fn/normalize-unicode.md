---
title: fn:normalize-unicode
outline: [2, 3]
---

# fn:normalize-unicode

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `$value` after applying Unicode normalization.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-normalize-unicode)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-normalize-unicode)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:normalize-unicode($value as xs:string?, $form as xs:string? := "NFC") as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-normalize-unicode`): 44 passed, 0 failed, 0 errors, 6 not run
