---
title: fn:subsequence
outline: [2, 3]
---

# fn:subsequence

<span class="ref-badge ref-complete">Complete</span>

Returns a contiguous run of items given a start position and an optional length; without a length, it runs to the end.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-subsequence)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:subsequence(
  $input as item()*,
  $start as xs:numeric,
  $length as xs:numeric? := ()
) as item()*
```

## When to use it

The classic way to page through results: `subsequence($rows, ($page - 1) * $size + 1, $size)`. For runs counted from the end, steps or reversed order, `slice` is more flexible.

## Examples

```xquery
subsequence(("a", "b", "c", "d"), 2, 2)
```

sxml prints:

```text
"b"
"c"
```

### Without a length, to the end

```xquery
subsequence(("a", "b", "c", "d"), 3)
```

sxml prints:

```text
"c"
"d"
```

### The second page of three

```xquery
subsequence(1 to 10, (2 - 1) * 3 + 1, 3)
```

sxml prints:

```text
4
5
6
```

### A start before 1 shortens the run

```xquery
subsequence(("a", "b", "c", "d"), 0, 2)
```

sxml prints:

```text
"a"
```

## Notes

- The positions are rounded, then the items kept are those with `position() ge round($start)` and `position() lt round($start) + round($length)`: a start of 0 with a length of 2 keeps only item 1, and `1.5` rounds to 2.

## Conformance

- **W3C QT4 test suite** (`fn-subsequence`): 122 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:slice](/reference/fn/slice), [fn:items-at](/reference/fn/items-at), [fn:head](/reference/fn/head), [fn:tail](/reference/fn/tail), [fn:remove](/reference/fn/remove)
