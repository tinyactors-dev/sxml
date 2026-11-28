---
title: fn:message
outline: [2, 3]
---

# fn:message

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Outputs trace information and discards the result.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-message)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Diagnostic tracing](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-message)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:message($input as item()*, $label as xs:string? := ()) as empty-sequence()
```

## Conformance

- **W3C QT4 test suite** (`fn-message`): 15 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here
