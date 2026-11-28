---
title: map:remove
outline: [2, 3]
---

# map:remove

<span class="ref-badge ref-complete">Complete</span>

Returns a copy of a map without the entries for the given keys. Keys the map does not have are ignored.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-remove)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:remove($map as map(*), $keys as xs:anyAtomicType*) as map(*)
```

## When to use it

Use it to drop known keys, such as internal fields before serializing. To drop entries by a test on their keys or values, use `map:filter`.

## Examples

```xquery
map:remove({ "a": 1, "b": 2, "c": 3 }, ("a", "c", "zz"))
```

sxml prints:

```text
{"b":2}
```

### No keys, no change

```xquery
map:remove({ "a": 1 }, ())
```

sxml prints:

```text
{"a":1}
```

## Conformance

- **W3C QT4 test suite** (`map-remove`): 20 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[map:filter](/reference/map/filter), [map:put](/reference/map/put), [map:contains](/reference/map/contains), [array:remove](/reference/array/remove)
