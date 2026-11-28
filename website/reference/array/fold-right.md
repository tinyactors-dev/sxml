---
title: array:fold-right
outline: [2, 3]
---

# array:fold-right

<span class="ref-badge ref-complete">Complete</span>

Walks an array from the last member to the first, calling a function with each member and the result so far, and returns the final result.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-fold-right)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:fold-right(
  $array as array(*),
  $init as item()*,
  $action as fn($member as item()*, $acc as item()*) as item()*
) as item()*
```

## When to use it

Use it when the result is built from the end, such as a list made by prepending. For most sums and counts, `array:fold-left` is the usual choice.

## Examples

### Right to left

```xquery
array:fold-right(["a", "b", "c"], "", fn($m, $acc) { $acc || $m })
```

sxml prints:

```text
"cba"
```

### Prepending keeps the order

```xquery
array:fold-right([1, 2, 3], [], fn($m, $acc) { array:insert-before($acc, 1, $m * 10) })
```

sxml prints:

```text
[10,20,30]
```

## Notes

- The member comes first and the accumulator second: `fn($member, $acc)`, the reverse of `array:fold-left`.

## Conformance

- **W3C QT4 test suite** (`array-fold-right`): 12 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[array:fold-left](/reference/array/fold-left), [fn:fold-right](/reference/fn/fold-right)
