---
title: fn:concat
outline: [2, 3]
---

# fn:concat

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the concatenation of the arguments, treated as sequences of strings.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-concat)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-concat)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:concat($values as xs:anyAtomicType* := ()) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-concat`, `op-bang`, `op-concat`): 220 passed, 0 failed, 0 errors, 8 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here
