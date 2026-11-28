---
title: array:slice
outline: [2, 3]
---

# array:slice

<span class="ref-badge ref-complete">Complete</span>

Selects members by start, end and step, like Python's slices: negative positions count from the end, a negative step goes backwards, and the end is inclusive.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-slice)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:slice(
  $array as array(*),
  $start as xs:integer? := 0,
  $end as xs:integer? := 0,
  $step as xs:integer? := 0
) as array(*)
```

## When to use it

Reach for it to take the last few members (`start := -3`) or every other one (`step := 2`). It never raises an out-of-bounds error, which makes it forgiving where `array:subarray` is strict. Arguments are easiest to read by keyword.

## Examples

```xquery
array:slice(["a", "b", "c", "d", "e"], start := 2, end := 4)
```

sxml prints:

```text
["b","c","d"]
```

### From the end

```xquery
array:slice(["a", "b", "c", "d", "e"], start := -2)
```

sxml prints:

```text
["d","e"]
```

### A step, forwards and backwards

```xquery
array:slice(["a", "b", "c", "d", "e"], start := 2, step := 2),
array:slice(["a", "b", "c", "d", "e"], start := 5, end := 1, step := -2)
```

sxml prints:

```text
["b","d"]
["e","c","a"]
```

## Notes

- An end before the start reverses: `start := 4, end := 2` gives the fourth, third and second members. So a start past the end of the array does not give `[]`: `start := 7` on five members gives `[ "e" ]`.

## Conformance

- **W3C QT4 test suite** (`array-slice`): 91 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 22 passed, 0 failed, 0 not run here

## See also

[array:subarray](/reference/array/subarray), [fn:slice](/reference/fn/slice), [array:reverse](/reference/array/reverse)
