---
title: fn:while-do
outline: [2, 3]
---

# fn:while-do

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Processes a supplied value repeatedly, continuing while some condition remains true, and returning the first value that does not satisfy the condition.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-while-do)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-while-do)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:while-do(
  $input as item()*,
  $predicate as fn($input as item()*, $pos as xs:integer) as xs:boolean?,
  $action as fn($input as item()*, $pos as xs:integer) as item()*
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-while-do`): 30 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here
