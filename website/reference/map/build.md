---
title: map:build
outline: [2, 3]
---

# map:build

<span class="ref-badge ref-complete">Complete</span>

Builds a map from a sequence by computing a key (and optionally a value) for each item. Items whose keys are equal are grouped: by default their values are concatenated under one entry.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-build)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:build(
  $input as item()*,
  $key as (fn($item as item(), $pos as xs:integer) as xs:anyAtomicType*)? := fn:identity#1,
  $value as (fn($item as item(), $pos as xs:integer) as item()*)? := fn:identity#1,
  $options as map(*)? := {}
) as map(*)
```

## When to use it

Reach for it to index or group a sequence in one call: records by id, words by first letter, orders by customer. To combine maps you already have, use `map:merge`.

## Examples

### Grouping by a computed key

```xquery
map:build(("apple", "avocado", "banana"), substring(?, 1, 1))
```

sxml prints:

```text
{"a":("apple","avocado"),"b":"banana"}
```

### An index of elements by an attribute

With this document as the context item:

```xml
<orders><order id="A1" total="20"/><order id="B7" total="35"/></orders>
```

```xquery
map:build(//order, fn { string(@id) }, fn { number(@total) })?B7
```

sxml prints:

```text
3.5e1
```

### Combining duplicates with a function

```xquery
map:build(("apple", "avocado", "banana"), substring(?, 1, 1),
  string-length#1, { "duplicates": fn($a, $b) { $a + $b } })
```

sxml prints:

```text
{"a":12,"b":6}
```

### Refusing duplicates

```xquery
map:build((1, 2), fn { "k" }, (), { "duplicates": "reject" })
```

raises `err:FOJS0003`.

## Notes

- The key function may return several keys (the item is added under each) or none (the item is left out). The `duplicates` option takes the same values as for `map:merge`: `combine` (the default here), `use-first`, `use-last`, `use-any`, `reject` or a function.
- Both callbacks are also given the item's position as a second argument, so `fn($item, $pos) { $pos }` numbers the items.

## Conformance

- **W3C QT4 test suite** (`map-build`): 60 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 5 not run here

## See also

[map:merge](/reference/map/merge), [map:entry](/reference/map/entry), [fn:partition](/reference/fn/partition), [array:build](/reference/array/build)
