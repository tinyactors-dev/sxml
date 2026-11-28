---
title: map:contains
outline: [2, 3]
---

# map:contains

<span class="ref-badge ref-complete">Complete</span>

Tells whether a map has an entry for a key, whatever its value, even when the value is the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-contains)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:contains($map as map(*), $key as xs:anyAtomicType) as xs:boolean
```

## When to use it

Use it instead of testing `exists($map?key)`, which cannot tell a missing key from a key whose value is `()`.

## Examples

### A key with an empty value is still there

```xquery
map:contains({ "note": () }, "note"), exists({ "note": () }?note)
```

sxml prints:

```text
true()
false()
```

### Numbers are compared by value

```xquery
map:contains({ 1: "one" }, 1.0), map:contains({ "1": "one" }, 1)
```

sxml prints:

```text
true()
false()
```

## Notes

- Keys match as `fn:atomic-equal` decides: `1` and `1.0` are the same key, the string `"1"` and the integer `1` are not, and string comparison is by codepoint, so `"A"` does not find `"a"`.

## Conformance

- **W3C QT4 test suite** (`map-contains`): 28 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[map:get](/reference/map/get), [map:keys](/reference/map/keys), [map:size](/reference/map/size)
