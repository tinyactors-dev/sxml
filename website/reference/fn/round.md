---
title: fn:round
outline: [2, 3]
---

# fn:round

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Rounds a value to a specified number of decimal places, with control over how the rounding takes place.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-round)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on numeric values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-round)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:round(
  $value as xs:numeric?,
  $precision as xs:integer? := 0,
  $mode as enum('floor', 'ceiling', 'toward-zero', 'away-from-zero', 'half-to-floor', 'half-to-ceiling', 'half-toward-zero', 'half-away-from-zero', 'half-to-even')? := 'half-to-ceiling'
) as xs:numeric?
```

## Conformance

- **W3C QT4 test suite** (`fn-round`): 380 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 21 passed, 0 failed, 4 not run here
- **Declared type:** parameter $mode: the specification declares enum('floor', 'ceiling', 'toward-zero', 'away-from-zero', 'half-to-floor', 'half-to-ceiling', 'half-toward-zero', 'half-away-from-zero', 'half-to-even')?, sxml xs:string?
