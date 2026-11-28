---
title: array:sort-by
outline: [2, 3]
---

# array:sort-by

<span class="ref-badge ref-complete">Complete</span>

Sorts the members of an array by one or more sort keys, each a record with a `key` function, an `order` (`ascending` or `descending`) and a `collation`. Later keys break ties of earlier ones.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-sort-by)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:sort-by($array as array(*), $keys as fn:array-sort-key-record*) as array(*)
```

## When to use it

The general form of `array:sort`: use it for descending order and for sorting records by several fields, as an `order by` clause does.

## Examples

### Descending; ties keep their order

```xquery
array:sort-by([ { "n": "pen", "p": 2 }, { "n": "ink", "p": 7 }, { "n": "pad", "p": 2 } ],
  { "key": fn { ?p }, "order": "descending" })
```

sxml prints:

```text
[{"n":"ink","p":7},{"n":"pen","p":2},{"n":"pad","p":2}]
```

### Two keys

```xquery
array:sort-by([ { "n": "pen", "p": 2 }, { "n": "ink", "p": 7 }, { "n": "pad", "p": 2 } ],
  ({ "key": fn { ?p } }, { "key": fn { ?n } }))
```

sxml prints:

```text
[{"n":"pad","p":2},{"n":"pen","p":2},{"n":"ink","p":7}]
```

### A record without a key sorts by value

```xquery
array:sort-by([3, 1, 2], { "order": "descending" })
```

sxml prints:

```text
[3,2,1]
```

## Conformance

- **W3C QT4 test suite** (`array-sort-by`): 56 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
- **Declared type:** parameter $keys: the specification declares fn:array-sort-key-record*, sxml map(*)*

## See also

[array:sort](/reference/array/sort), [array:sort-with](/reference/array/sort-with), [fn:sort-by](/reference/fn/sort-by)
