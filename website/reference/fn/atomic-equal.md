---
title: fn:atomic-equal
outline: [2, 3]
---

# fn:atomic-equal

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Determines whether two atomic items are equal, under the rules used for comparing keys in a map.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-atomic-equal)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-atomic-equal)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:atomic-equal($value1 as xs:anyAtomicType, $value2 as xs:anyAtomicType) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-atomic-equal`): 30 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 16 passed, 0 failed, 0 not run here
