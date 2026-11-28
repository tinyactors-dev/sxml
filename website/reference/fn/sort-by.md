---
title: fn:sort-by
outline: [2, 3]
---

# fn:sort-by

<span class="ref-badge ref-complete">Complete</span>

Sorts a sequence by one or more sort keys, each a record with a `key` function, an `order` (`"ascending"` or `"descending"`) and a `collation`; later keys break ties of earlier ones.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-sort-by)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:sort-by($input as item()*, $keys as fn:sort-key-record*) as item()*
```

## When to use it

The function form of an XQuery `order by` clause or of `xsl:sort`: use it for descending order and for several keys. With a single ascending key, `sort` is enough.

## Examples

### Descending

```xquery
sort-by((3, 1, 2), { "order": "descending" })
```

sxml prints:

```text
3
2
1
```

### By priority, highest first, then by name

With this document as the context item:

```xml
<tickets><t id="b" priority="2"/><t id="a" priority="2"/><t id="c" priority="1"/></tickets>
```

```xquery
sort-by(/tickets/t, (
  { "key": fn($t) { xs:integer($t/@priority) }, "order": "descending" },
  { "key": fn($t) { string($t/@id) } }
)) ! string(@id)
```

sxml prints:

```text
"a"
"b"
"c"
```

### A collation for one key

```xquery
sort-by(("b", "C", "a"), { "collation": "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive" })
```

sxml prints:

```text
"a"
"b"
"C"
```

## Notes

- A missing `key` is `data#1`, so untyped values from a document sort as strings; cast in the key function to sort them as numbers or dates.

## Conformance

- **W3C QT4 test suite** (`fn-sort-by`): 66 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 3 not run here
- **Declared type:** parameter $keys: the specification declares fn:sort-key-record*, sxml map(*)*

## See also

[fn:sort](/reference/fn/sort), [fn:sort-with](/reference/fn/sort-with), [fn:highest](/reference/fn/highest), [fn:lowest](/reference/fn/lowest)
