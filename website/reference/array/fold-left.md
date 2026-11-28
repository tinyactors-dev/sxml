---
title: array:fold-left
outline: [2, 3]
---

# array:fold-left

<span class="ref-badge ref-complete">Complete</span>

Walks an array from the first member to the last, calling a function with the result so far and the next member, and returns the final result.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-fold-left)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:fold-left(
  $array as array(*),
  $init as item()*,
  $action as fn($acc as item()*, $member as item()*) as item()*
) as item()*
```

## When to use it

The array counterpart of `fn:fold-left`, for when each member is a sequence that must stay whole. On a flat array, `fold-left($array?*, ...)` does the same.

## Examples

### A sum

```xquery
array:fold-left([1, 2, 3], 0, fn($acc, $m) { $acc + $m })
```

sxml prints:

```text
6
```

### Members are passed whole

```xquery
array:fold-left([ (1, 2), 3, () ], 0, fn($acc, $m) { $acc + count($m) })
```

sxml prints:

```text
3
```

### Left to right

```xquery
array:fold-left(["a", "b", "c"], "", fn($acc, $m) { $acc || $m })
```

sxml prints:

```text
"abc"
```

## Notes

- The accumulator comes first: `fn($acc, $member)`. In `array:fold-right` the order is the other way round.

## Conformance

- **W3C QT4 test suite** (`array-fold-left`): 11 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[array:fold-right](/reference/array/fold-right), [fn:fold-left](/reference/fn/fold-left), [array:for-each](/reference/array/for-each)
