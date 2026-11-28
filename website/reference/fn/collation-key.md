---
title: fn:collation-key
outline: [2, 3]
---

# fn:collation-key

<span class="ref-badge ref-complete">Complete</span>

Turns a string into an opaque `xs:base64Binary` key such that two strings that the collation considers equal get equal keys, and keys order as the strings do under that collation.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison of strings](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-collation-key)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:collation-key(
  $value as xs:string,
  $collation as xs:string? := fn:default-collation()
) as xs:base64Binary
```

## When to use it

Map keys are compared by codepoints, never by a collation. Use the collation key as the map key when you want "Apple" and "apple" (or "resume" and "Résumé") to land on the same entry.

## Examples

### Equal under the collation, equal keys

```xquery
let $c := collation({ "strength": "primary" })
return collation-key("Résumé", $c) eq collation-key("resume", $c)
```

sxml prints:

```text
true()
```

### Grouping map keys case-insensitively

```xquery
let $c := collation({ "strength": "secondary" })
return map:build(("Apple", "apple", "APPLE", "pear"), collation-key(?, $c)) => map:size()
```

sxml prints:

```text
2
```

### An unknown collation

```xquery
collation-key("a", "http://example.com/my-collation")
```

raises `err:FOCH0002`.

## Notes

- The bytes of a key are sxml's own and may change between versions; compare keys with each other, never store them or compare them with keys made elsewhere.
- The value must be a single string: `collation-key(())` is a type error, not the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-collation-key`): 37 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:collation](/reference/fn/collation), [fn:compare](/reference/fn/compare), [map:build](/reference/map/build), [fn:distinct-values](/reference/fn/distinct-values)
