---
title: fn:system-properties
outline: [2, 3]
---

# fn:system-properties

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns information about the processor.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-system-properties)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-system-properties)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:system-properties() as map(xs:QName, xs:anyAtomicType)
```

## Conformance

- **W3C QT4 test suite** (`fn-system-properties`): 23 passed, 0 failed, 0 errors, 12 not run
- **The specification's examples:** 1 passed, 0 failed, 2 not run here
