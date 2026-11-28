---
title: array:sort-with
outline: [2, 3]
---

# array:sort-with

<span class="ref-badge ref-complete">Complete</span>

Sorts the members of an array with comparator functions: each returns a negative integer, zero or a positive integer for "before", "equal" and "after". Later comparators break ties of earlier ones.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-sort-with)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:sort-with(
  $array as array(*),
  $comparators as (fn($member1 as item()*, $member2 as item()*) as xs:integer)+
) as array(*)
```

## When to use it

Use it when the order is easiest to write as a comparison of two members, such as `compare#2` or a difference of numbers. When the order is by a key, `array:sort-by` is simpler.

## Examples

### Descending by a difference

```xquery
array:sort-with([3, 1, 2], fn($a, $b) { $b - $a })
```

sxml prints:

```text
[3,2,1]
```

### By length, then alphabetically

```xquery
array:sort-with(["pear", "fig", "kiwi", "apple"],
  (fn($a, $b) { string-length($a) - string-length($b) }, compare#2))
```

sxml prints:

```text
["fig","kiwi","pear","apple"]
```

## Notes

- The sort is stable: members the comparators call equal keep their order, so `["pear", "fig", "kiwi"]` sorted by length alone keeps `"pear"` before `"kiwi"`.

## Conformance

- **W3C QT4 test suite** (`array-sort-with`): 25 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[array:sort-by](/reference/array/sort-by), [array:sort](/reference/array/sort), [fn:sort-with](/reference/fn/sort-with), [fn:compare](/reference/fn/compare)
