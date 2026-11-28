---
title: fn:sort-with
outline: [2, 3]
---

# fn:sort-with

<span class="ref-badge ref-complete">Complete</span>

Sorts a sequence with comparator functions that take two items and return a negative, zero or positive integer; later comparators break ties of earlier ones, and the sort is stable.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-sort-with)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:sort-with(
  $input as item()*,
  $comparators as (fn($item1 as item(), $item2 as item()) as xs:integer)+
) as item()*
```

## When to use it

Use it when the order is easiest to express as "which of these two comes first", as in Java's or JavaScript's sort, or to reuse `compare`. When each item has a key, `sort` or `sort-by` is simpler.

## Examples

### Descending, by swapping the arguments

```xquery
sort-with((3, 1, 2), fn($a, $b) { compare($b, $a) })
```

sxml prints:

```text
3
2
1
```

### By length, then alphabetically

```xquery
sort-with(("bb", "a", "ccc", "ab"), (fn($a, $b) { compare(string-length($a), string-length($b)) }, compare#2))
```

sxml prints:

```text
"a"
"ab"
"bb"
"ccc"
```

### By age, then name

With this document as the context item:

```xml
<people><person name="Josipa" age="8"/><person name="Jade" age="6"/><person name="Jie" age="8"/></people>
```

```xquery
sort-with(/people/person, (fn($a, $b) { compare(xs:integer($a/@age), xs:integer($b/@age)) }, fn($a, $b) { compare($a/@name, $b/@name) })) ! string(@name)
```

sxml prints:

```text
"Jade"
"Jie"
"Josipa"
```

## Notes

- A comparator must be consistent (if a comes before b and b before c, then a before c); one that is not gives an order that depends on the sorting algorithm.

## Conformance

- **W3C QT4 test suite** (`fn-sort-with`): 24 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:sort](/reference/fn/sort), [fn:sort-by](/reference/fn/sort-by), [fn:compare](/reference/fn/compare)
