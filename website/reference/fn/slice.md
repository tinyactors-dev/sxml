---
title: fn:slice
outline: [2, 3]
---

# fn:slice

<span class="ref-badge ref-complete">Complete</span>

Selects items by a start position, an inclusive end position and a step, as Python's slices do; negative positions count from the end and a negative step walks backwards.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-slice)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:slice(
  $input as item()*,
  $start as xs:integer? := 0,
  $end as xs:integer? := 0,
  $step as xs:integer? := 0
) as item()*
```

## When to use it

Use it for "the last three", "every other one" or a reversed range, which `subsequence` cannot express. An omitted or zero start and end mean "from the start" and "to the end" (the other way round for a negative step), and an omitted or zero step is 1, or -1 when the start is after the end. Name the arguments you give: `slice($in, step := 2)`.

## Examples

### From the second to the fourth item

```xquery
slice(("a", "b", "c", "d", "e"), 2, 4)
```

sxml prints:

```text
"b"
"c"
"d"
```

### The last two, and every other item

```xquery
slice(("a", "b", "c", "d", "e"), -2), slice(("a", "b", "c", "d", "e"), step := 2)
```

sxml prints:

```text
"d"
"e"
"a"
"c"
"e"
```

### A start after the end walks backwards

```xquery
slice(("a", "b", "c", "d", "e"), 4, 2)
```

sxml prints:

```text
"d"
"c"
"b"
```

### All but the last three

```xquery
slice(1 to 10, end := -4)
```

sxml prints:

```text
1
2
3
4
5
6
7
```

## Notes

- Unlike Python, the end is inclusive and positions start at 1: `slice($in, 2, 4)` is `$in[position() = 2 to 4]`.

## Conformance

- **W3C QT4 test suite** (`fn-slice`): 104 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 24 passed, 0 failed, 0 not run here

## See also

[fn:subsequence](/reference/fn/subsequence), [fn:items-at](/reference/fn/items-at), [fn:reverse](/reference/fn/reverse), [array:slice](/reference/array/slice)
