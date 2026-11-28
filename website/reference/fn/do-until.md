---
title: fn:do-until
outline: [2, 3]
---

# fn:do-until

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Processes a supplied value repeatedly, continuing when some condition is false, and returning the value that satisfies the condition.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-do-until)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-do-until)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:do-until(
  $input as item()*,
  $action as fn($input as item()*, $pos as xs:integer) as item()*,
  $predicate as fn($input as item()*, $pos as xs:integer) as xs:boolean?
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-do-until`): 25 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
