---
title: map:entries
outline: [2, 3]
---

# map:entries

<span class="ref-badge ref-complete">Complete</span>

Splits a map into a sequence of single-entry maps, one per entry, in the map's order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-entries)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:entries($map as map(*)) as map(*)*
```

## When to use it

Use it to process entries with ordinary sequence operations (filtering, sorting, `for`) and put them back together with `map:merge`. For a key and its value as two arguments, `map:for-each` is often simpler.

## Examples

```xquery
map:entries({ "a": 1, "b": (2, 3) })
```

sxml prints:

```text
{"a":1}
{"b":(2,3)}
```

### Round trip through map:merge

```xquery
map:merge(reverse(map:entries({ "a": 1, "b": 2 })))
```

sxml prints:

```text
{"b":2,"a":1}
```

### The empty map has no entries

```xquery
count(map:entries({}))
```

sxml prints:

```text
0
```

## Conformance

- **W3C QT4 test suite** (`map-entries`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[map:entry](/reference/map/entry), [map:merge](/reference/map/merge), [map:for-each](/reference/map/for-each), [map:keys](/reference/map/keys)
