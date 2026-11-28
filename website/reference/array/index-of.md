---
title: array:index-of
outline: [2, 3]
---

# array:index-of

<span class="ref-badge ref-complete">Complete</span>

Returns the positions of the members that are deep-equal to a target value, in ascending order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-index-of)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:index-of(
  $array as array(*),
  $target as item()*,
  $collation as xs:string? := fn:default-collation()
) as xs:integer*
```

## When to use it

The target is compared with each member as a whole, so it can find a member that is a sequence. For a test other than equality, use `array:index-where`.

## Examples

```xquery
array:index-of([10, 20, 30, 20], 20)
```

sxml prints:

```text
2
4
```

### Members that are sequences

```xquery
array:index-of([ (), 1, (5, 6) ], (5, 6))
```

sxml prints:

```text
3
```

### With a collation

```xquery
array:index-of(["a", "B"], "b",
  "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")
```

sxml prints:

```text
2
```

## Notes

- Comparison is `deep-equal`, not `=`: the string `"1"` does not match the integer `1`.

## Conformance

- **W3C QT4 test suite** (`array-index-of`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[array:index-where](/reference/array/index-where), [fn:index-of](/reference/fn/index-of), [array:get](/reference/array/get)
