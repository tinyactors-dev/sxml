---
title: map:filter
outline: [2, 3]
---

# map:filter

<span class="ref-badge ref-complete">Complete</span>

Returns a map with only the entries for which a predicate, called with each key and value, returns true. The order of the kept entries is unchanged.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-filter)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:filter(
  $map as map(*),
  $predicate as fn($key as xs:anyAtomicType, $value as item()*, $pos as xs:integer) as xs:boolean?
) as map(*)
```

## When to use it

Use it to select entries by their values or by a test on the key. To drop known keys, `map:remove` is simpler.

## Examples

### By value

```xquery
map:filter({ "pen": 2, "ink": 7, "pad": 4 }, fn($k, $v) { $v ge 4 })
```

sxml prints:

```text
{"ink":7,"pad":4}
```

### By key

```xquery
map:filter({ "id": 1, "_rev": 3, "name": "x" }, fn($k) { not(starts-with($k, "_")) })
```

sxml prints:

```text
{"id":1,"name":"x"}
```

### By position

```xquery
map:filter({ "a": 1, "b": 2, "c": 3 }, fn($k, $v, $pos) { $pos ne 2 })
```

sxml prints:

```text
{"a":1,"c":3}
```

## Notes

- The predicate may declare fewer parameters than three: a function of the key alone, or of the key and value, is accepted.

## Conformance

- **W3C QT4 test suite** (`map-filter`): 18 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[map:remove](/reference/map/remove), [map:for-each](/reference/map/for-each), [fn:filter](/reference/fn/filter), [array:filter](/reference/array/filter)
