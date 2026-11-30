---
title: fn:scan
outline: [2, 3]
---

# fn:scan

<span class="ref-badge ref-complete">Complete</span>

Works like `fold-left` but returns every intermediate result, the initial value first, each wrapped in an array.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-scan)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:scan(
  $input as item()*,
  $init as item()*,
  $action as fn($acc as item()*, $item as item(), $pos as xs:integer) as item()*
) as array(item()*)*
```

## When to use it

Use it for running totals, balances after each transaction, or any state you want to see step by step. The results are arrays because each may be a sequence. Use `?*` or `array:get(., 1)` to unwrap them. With `take-while` as the consumer, sxml computes each accumulator only when the predicate needs it.

## Examples

### Running totals

```xquery
scan((1, 2, 3), 0, fn($total, $x) { $total + $x })
```

sxml prints:

```text
[0]
[1]
[3]
[6]
```

### A balance after each transaction

```xquery
scan((20, -5, -8), 100, fn($balance, $amount) { $balance + $amount }) ! ?*
```

sxml prints:

```text
100
120
115
107
```

### The empty sequence gives the initial value

```xquery
scan((), 0, fn($total, $x) { $total + $x })
```

sxml prints:

```text
[0]
```

### Stop an unbounded running total at a threshold

```xquery
take-while(
  scan(generate(1, fn { . + 1 }), 0, fn($total, $next) { $total + $next }),
  fn { ?1 lt 6 }
)?1
```

sxml prints:

```text
0
1
3
```

## Notes

- There is one more result than input items. `foot(...)` of the result is the array holding what `fold-left` would return.

## Conformance

- **W3C QT4 test suite** (`fn-scan`): 11 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:fold-left](/reference/fn/fold-left), [fn:generate](/reference/fn/generate), [fn:take-while](/reference/fn/take-while), [fn:partition](/reference/fn/partition)
