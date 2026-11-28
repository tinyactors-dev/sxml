---
title: fn:fold-left
outline: [2, 3]
---

# fn:fold-left

<span class="ref-badge ref-complete">Complete</span>

Combines the items of a sequence from left to right: starting from an initial value, it calls a function with the result so far and the next item, and returns the last result.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-fold-left)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:fold-left(
  $input as item()*,
  $init as item()*,
  $action as fn($acc as item()*, $item as item()) as item()*
) as item()*
```

## When to use it

The general loop with an accumulator: running totals, building a map, applying a list of edits in order. For sums and counts the built-ins (`sum`, `count`) are shorter; to keep every intermediate result, use `scan`.

## Examples

```xquery
fold-left((1, 2, 3), 0, fn($total, $x) { $total + $x })
```

sxml prints:

```text
6
```

### The grouping is from the left

```xquery
fold-left((1, 2, 3), "0", fn($acc, $x) { "(" || $acc || "+" || $x || ")" })
```

sxml prints:

```text
"(((0+1)+2)+3)"
```

### Counting words into a map

```xquery
fold-left(tokenize("to be or not to be"), {}, fn($counts, $word) { map:put($counts, $word, ($counts($word), 0)[1] + 1) })?be
```

sxml prints:

```text
2
```

## Notes

- The function takes the accumulator first and the item second; for `fold-right` it is the other way round.

## Conformance

- **W3C QT4 test suite** (`fn-fold-left`): 31 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[fn:fold-right](/reference/fn/fold-right), [fn:scan](/reference/fn/scan), [fn:for-each](/reference/fn/for-each), [fn:sum](/reference/fn/sum), [fn:do-until](/reference/fn/do-until)
