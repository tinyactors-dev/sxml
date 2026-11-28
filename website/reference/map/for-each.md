---
title: map:for-each
outline: [2, 3]
---

# map:for-each

<span class="ref-badge ref-complete">Complete</span>

Calls a function with each key and value of a map, in the map's order, and returns the concatenated results as a sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-for-each)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:for-each(
  $map as map(*),
  $action as fn($key as xs:anyAtomicType, $value as item()*, $pos as xs:integer) as item()*
) as item()*
```

## When to use it

Use it to turn a map into something else: lines of text, elements, a sum. The result is a sequence, not a map; to change the values and keep a map, wrap the call in `map:merge` with `map:entry`, or use `map:build` over `map:keys`.

## Examples

```xquery
map:for-each({ "pen": 2, "ink": 7 }, fn($k, $v) { $k || "=" || $v })
```

sxml prints:

```text
"pen=2"
"ink=7"
```

### Back into a map with new values

```xquery
map:merge(map:for-each({ "pen": 2, "ink": 7 }, fn($k, $v) { map:entry($k, $v * 10) }))
```

sxml prints:

```text
{"pen":20,"ink":70}
```

### Elements from entries

```xquery
map:for-each({ "sku": "P1", "qty": 3 }, fn($k, $v) { element { $k } { $v } })
```

sxml prints:

```text
<sku>P1</sku>
<qty>3</qty>
```

## Notes

- The function may also take a third parameter, the entry's position.

## Conformance

- **W3C QT4 test suite** (`map-for-each`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[map:filter](/reference/map/filter), [map:entries](/reference/map/entries), [map:keys](/reference/map/keys), [array:for-each](/reference/array/for-each), [fn:for-each](/reference/fn/for-each)
