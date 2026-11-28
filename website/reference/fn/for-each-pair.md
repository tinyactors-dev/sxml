---
title: fn:for-each-pair
outline: [2, 3]
---

# fn:for-each-pair

<span class="ref-badge ref-complete">Complete</span>

Walks two sequences side by side, calling a function on the first items of both, then the second items, and so on, and returns all the results; it stops at the end of the shorter sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-for-each-pair)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:for-each-pair(
  $input1 as item()*,
  $input2 as item()*,
  $action as fn($item1 as item(), $item2 as item(), $pos as xs:integer) as item()*
) as item()*
```

## When to use it

Use it to combine parallel lists: headers with values, quantities with prices, a sequence with itself shifted by one. The function may take the position as a third argument.

## Examples

```xquery
for-each-pair((1, 2, 3), (10, 20), fn($a, $b) { $a + $b })
```

sxml prints:

```text
11
22
```

### Quantities times prices

```xquery
sum(for-each-pair((2, 1, 3), (9.5, 4, 1.25), fn($qty, $price) { $qty * $price }))
```

sxml prints:

```text
26.75
```

### Differences between neighbours

With `$readings` bound to:

```xquery
(3, 7, 12, 14)
```

```xquery
for-each-pair(tail($readings), $readings, fn($next, $prev) { $next - $prev })
```

sxml prints:

```text
4
5
2
```

## Conformance

- **W3C QT4 test suite** (`fn-for-each-pair`): 48 passed, 0 failed, 0 errors, 7 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:for-each](/reference/fn/for-each), [fn:fold-left](/reference/fn/fold-left), [array:for-each-pair](/reference/array/for-each-pair)
