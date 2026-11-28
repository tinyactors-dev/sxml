---
title: map:entry
outline: [2, 3]
---

# map:entry

<span class="ref-badge ref-complete">Complete</span>

Makes a map with exactly one entry, from a key and a value.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-entry)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:entry($key as xs:anyAtomicType, $value as item()*) as map(*)
```

## When to use it

Its use is building maps whose keys are computed, typically as `map:merge(for ... return map:entry(...))`. A literal key is shorter as a map constructor: `{ "a": 1 }`.

## Examples

```xquery
map:entry("sizes", (1, 2, 3))
```

sxml prints:

```text
{"sizes":(1,2,3)}
```

### Computed keys, merged into one map

```xquery
map:merge(for $w in ("ink", "paper") return map:entry($w, string-length($w)))
```

sxml prints:

```text
{"ink":3,"paper":5}
```

### The key must be a single atomic value

```xquery
map:entry(("a", "b"), 1)
```

raises `err:XPTY0004`.

## Conformance

- **W3C QT4 test suite** (`map-entry`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[map:merge](/reference/map/merge), [map:put](/reference/map/put), [map:entries](/reference/map/entries), [map:build](/reference/map/build)
