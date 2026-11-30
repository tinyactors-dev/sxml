---
title: fn:key
outline: [2, 3]
---

# fn:key

<span class="ref-badge ref-complete">Complete</span>

Returns the nodes an `xsl:key` declaration indexes under one or more values, in document order. XSLT only.

- **Specification:** [XSLT 4.0, Keys](https://qt4cg.org/specifications/xslt-40/Overview.html#func-key)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:key(
  $key-name as (xs:string | xs:QName),
  $key-value as xs:anyAtomicType*,
  $top as node() := /
) as node()*
```

## When to use it

Declare a key once (`<xsl:key name="book" match="book" use="@id"/>`) and look nodes up by value anywhere in the stylesheet: to resolve references, join two parts of a document, or group in XSLT 1.0.

## Examples

### Resolving references

With this document as the context item:

```xml
<library><book id="b1" author="ann"/><book id="b2" author="bob"/><book id="b3" author="ann"/><loan book="b3"/><loan book="b9"/></library>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:key name="book" match="book" use="@id"/>
  <xsl:template match="/">
    <xsl:for-each select="//loan">
      <xsl:value-of select="@book, exists(key('book', @book))"/>
      <xsl:text>; </xsl:text>
    </xsl:for-each>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
b3 true; b9 false; 
```

### Several values, several nodes

With this document as the context item:

```xml
<library><book id="b1" author="ann"/><book id="b2" author="bob"/><book id="b3" author="ann"/><loan book="b3"/><loan book="b9"/></library>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:key name="by-author" match="book" use="@author"/>
  <xsl:template match="/">
    <xsl:value-of select="key('by-author', 'ann')/@id"/>
    <xsl:text> | </xsl:text>
    <xsl:value-of select="key('by-author', ('ann', 'bob'))/@id"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
b1 b3 | b1 b2 b3
```

### Searching another tree

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:key name="tag" match="item" use="tokenize(@tags)"/>
  <xsl:template match="/">
    <xsl:variable name="items">
      <item tags="new sale"/>
      <item tags="sale"/>
    </xsl:variable>
    <xsl:value-of select="count(key('tag', 'sale', $items)), count(key('tag', 'sale'))"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
2 0
```

## Notes

- The search covers the document of the context node unless the third argument names another tree or a subtree. A `use` expression that returns several values indexes the node under each.
- A name that no `xsl:key` declares raises `XTDE1260`. Values are compared as atomic values after atomization, so a key on `@id` matches the string `'b3'`.

## Conformance

- **W3C XSLT 4.0 test suite** (`key`): 101 passed, 2 failed, 0 errors, 1 not run

::: details Test suite discrepancies

- `key/key-004` (XT40, fail). XSLT 4.0 uses atomic-equal for key matching. The key is a double from number() and the lookup is a decimal with a different exact value.
- `key/key-070` (XT40, fail). XSLT 4.0 uses atomic-equal for key matching. NaN matches NaN under that comparison.

:::

## See also

[fn:map-for-key](/reference/fn/map-for-key), [fn:current](/reference/fn/current), [fn:document](/reference/fn/document), [fn:element-with-id](/reference/fn/element-with-id)
