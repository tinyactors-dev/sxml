---
title: fn:copy-of
outline: [2, 3]
---

# fn:copy-of

<span class="ref-badge ref-complete">Complete</span>

Returns a deep copy of each item of its argument, or of the context item: nodes become new, parentless trees, other items come back unchanged. XSLT only.

- **Specification:** [XSLT 4.0, Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-copy-of)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:copy-of($input as item()* := .) as item()*
```

## When to use it

Its main use is streaming: a copy of the current node can be kept and navigated freely after the stream has moved on, as in `xsl:for-each select="copy-of(record)"`. Outside streaming it cuts a node off from its tree, so `..` and the sibling axes find nothing. When you need the ancestors too, use `snapshot`.

## Examples

### A copy is a new node without a parent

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
    <xsl:value-of select="copy-of($book) is $book, copy-of($book)/@id, count(copy-of($book)/..)"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
false b2 0
```

### Copying the context item

With this document as the context item:

```xml
<library name="city"><book id="b1" author="ann"/><book id="b2" author="bob"/><book id="b3" author="ann"/></library>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:for-each select="//book">
      <xsl:value-of select="count(copy-of()/preceding-sibling::*)"/>
    </xsl:for-each>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
000
```

## Notes

- Atomic items, maps and arrays are returned as they are; only nodes are copied. Not available in XQuery or plain XPath (`XPST0017`).

## Conformance

- **W3C XSLT 4.0 test suite** (`copy-of`): 13 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:snapshot](/reference/fn/snapshot), [fn:current](/reference/fn/current)
