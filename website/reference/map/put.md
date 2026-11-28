---
title: map:put
outline: [2, 3]
---

# map:put

<span class="ref-badge ref-complete">Complete</span>

Returns a copy of a map with one key set to a new value: added when the key is new, replaced when it exists. The original map is not changed.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-put)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:put($map as map(*), $key as xs:anyAtomicType, $value as item()*) as map(*)
```

## When to use it

Maps are immutable values, so "updating" means binding the result: `let $m := map:put($m, "count", $m?count + 1)`. To set several keys at once, `map:merge` with the new entries first is one call.

## Examples

```xquery
map:put({ "pen": 2 }, "ink", 7)
```

sxml prints:

```text
{"pen":2,"ink":7}
```

### Replacing a value keeps the key in place

```xquery
map:put({ "pen": 2, "ink": 7 }, "pen", 5)
```

sxml prints:

```text
{"pen":5,"ink":7}
```

### The input map is unchanged

```xquery
let $m := { "pen": 2 } return (map:put($m, "pen", 0), $m)
```

sxml prints:

```text
{"pen":0}
{"pen":2}
```

## Conformance

- **W3C QT4 test suite** (`map-put`): 24 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[map:remove](/reference/map/remove), [map:merge](/reference/map/merge), [map:entry](/reference/map/entry), [array:put](/reference/array/put)
