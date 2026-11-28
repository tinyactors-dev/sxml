---
title: bin:find
outline: [2, 3]
---

# bin:find

<span class="ref-badge ref-complete">Complete</span>

Returns the zero-based offset of the first occurrence of a binary pattern at or after a given offset, or the empty sequence when there is none.

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-find)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:find(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $offset as xs:integer,
  $search as (xs:hexBinary | xs:base64Binary)
) as xs:integer?
```

## When to use it

Use it to locate a marker or delimiter in binary data, then cut around it with `bin:part`. To find the next occurrence, search again from the found offset plus one.

## Examples

```xquery
bin:find(bin:hex("AABBCCDD"), 0, bin:hex("DD"))
```

sxml prints:

```text
3
```

### Searching from an offset

```xquery
bin:find(bin:hex("AABBCCDDBBCC"), 2, bin:hex("BBCC"))
```

sxml prints:

```text
4
```

### Not found

```xquery
bin:find(bin:hex("AABBCCDD"), 0, bin:hex("FF"))
```

sxml prints:

```text

```

### The start offset must lie inside the value

```xquery
bin:find(bin:hex("AABB"), 3, bin:hex("AA"))
```

raises `err:index-out-of-range`.

## Notes

- An empty pattern is found at once: the result is `$offset`.

## Conformance

- **W3C QT4 test suite** (`bin-find`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[bin:part](/reference/bin/part), [bin:length](/reference/bin/length), [fn:index-of](/reference/fn/index-of)
