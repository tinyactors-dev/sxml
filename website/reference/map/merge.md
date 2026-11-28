---
title: map:merge
outline: [2, 3]
---

# map:merge

<span class="ref-badge ref-complete">Complete</span>

Combines a sequence of maps into one. When two maps share a key, the `duplicates` option decides what happens; by default the first map's value wins.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-merge)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:merge($maps as map(*)*, $options as map(*)? := {}) as map(*)
```

## When to use it

Use it to apply defaults (`map:merge(($given, $defaults))`), to assemble a map from computed `map:entry` calls, or to put back the output of `map:entries`. To build a map straight from a sequence of items, `map:build` is one step shorter.

## Examples

### The first value wins by default

```xquery
map:merge(({ "a": 1, "b": 2 }, { "b": 3, "c": 4 }))
```

sxml prints:

```text
{"a":1,"b":2,"c":4}
```

### Options over defaults

With `$defaults` bound to:

```xquery
{ "indent": false(), "method": "xml" }
```

With `$given` bound to:

```xquery
{ "indent": true() }
```

```xquery
map:merge(($given, $defaults), { "duplicates": "use-first" })
```

sxml prints:

```text
{"indent":true(),"method":"xml"}
```

### Keeping or combining every value

```xquery
map:merge(({ "a": 1 }, { "a": 2 }), { "duplicates": "combine" }),
map:merge(({ "a": 1 }, { "a": 2 }), { "duplicates": fn($x, $y) { $x + $y } })
```

sxml prints:

```text
{"a":(1,2)}
{"a":3}
```

### Refusing duplicates

```xquery
map:merge(({ "a": 1 }, { "a": 2 }), { "duplicates": "reject" })
```

raises `err:FOJS0003`.

## Notes

- The `duplicates` values are `use-first` (the default), `use-last`, `use-any`, `combine`, `reject`, or a function of the two values that returns the value to keep. Note that `map:build` defaults to `combine` instead.
- `map:merge(())` is the empty map `{}`.

## Conformance

- **W3C QT4 test suite** (`map-merge`): 46 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[map:build](/reference/map/build), [map:put](/reference/map/put), [map:entry](/reference/map/entry), [map:entries](/reference/map/entries)
