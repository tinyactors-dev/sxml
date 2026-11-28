---
title: fn:generate
outline: [2, 3]
---

# fn:generate

<span class="ref-badge ref-missing">Not implemented</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Delivers a potentially unbounded sequence based on a supplied initial value, together with a function for computing the next value.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-generate)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-generate)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:generate($init as item(), $step as fn(item(), xs:integer) as item()?) as item()*
```

## Conformance

sxml does not implement this function yet: a call raises `err:XPST0017`.

- **Test suite:** no test set is named for this function
