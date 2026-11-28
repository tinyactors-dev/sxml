---
title: fn:snapshot
outline: [2, 3]
---

# fn:snapshot

<span class="ref-badge ref-complete">Complete</span>

Copies each node of its argument (or the context item) together with copies of its ancestors and their attributes, but not its siblings or the ancestors' other children. XSLT only.

- **Specification:** [XSLT 4.0, Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-snapshot)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:snapshot($input as item()* := .) as item()*
```

## When to use it

Use it in streaming when a kept node must still answer questions about where it came from: `snapshot(record)/ancestor::file/@name` works on the copy, while the copy from `copy-of` has no ancestors at all.

## Examples

### The ancestors come with the copy

With this document as the context item:

```xml
<library name="city"><book id="b1" author="ann"/><book id="b2" author="bob"/><book id="b3" author="ann"/></library>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:variable name="book" select="//book[2]"/>
    <xsl:value-of select="snapshot($book)/../@name, count(copy-of($book)/..)"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
city 0
```

### But not the siblings

With this document as the context item:

```xml
<library name="city"><book id="b1" author="ann"/><book id="b2" author="bob"/><book id="b3" author="ann"/></library>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="count(//book[2]/../*), count(snapshot(//book[2])/../*)"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
3 1
```

## Notes

- A snapshot of an attribute keeps its parent element: `snapshot($book/@id)/..` is a copy of the book. Atomic items, maps and arrays are returned unchanged.

## Conformance

- **W3C XSLT 4.0 test suite** (`snapshot`): 35 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:copy-of](/reference/fn/copy-of)
