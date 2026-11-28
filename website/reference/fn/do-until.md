---
title: fn:do-until
outline: [2, 3]
---

# fn:do-until

<span class="ref-badge ref-complete">Complete</span>

Applies a function to a value repeatedly and stops as soon as a condition on the new value is true; the action always runs at least once.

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

## When to use it

A loop without recursion, for iterating to a fixed point or a threshold. Both functions also get the iteration number, starting at 1. When the input may already satisfy the condition and should then come back unchanged, use `while-do`, which tests first.

## Examples

### Doubling until past 100

```xquery
do-until(1, fn($x) { $x * 2 }, fn($x) { $x gt 100 })
```

sxml prints:

```text
128
```

### The action runs before the first test

```xquery
do-until(1000, fn($x) { $x * 2 }, fn($x) { $x gt 100 })
```

sxml prints:

```text
2000
```

### Using the iteration number

```xquery
do-until((), fn($seq, $pos) { ($seq, $pos) }, fn($seq, $pos) { $pos ge 3 })
```

sxml prints:

```text
1
2
3
```

## Notes

- The value may be any sequence, so the state can be several items, or a map for named parts.

## Conformance

- **W3C QT4 test suite** (`fn-do-until`): 25 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:while-do](/reference/fn/while-do), [fn:fold-left](/reference/fn/fold-left)
