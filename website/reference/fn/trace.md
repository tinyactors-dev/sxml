---
title: fn:trace
outline: [2, 3]
---

# fn:trace

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Provides an execution trace intended to be used in debugging queries.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-trace)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Diagnostic tracing](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-trace)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:trace($input as item()*, $label as xs:string? := ()) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-trace`): 31 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here
