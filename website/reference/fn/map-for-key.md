---
title: fn:map-for-key
outline: [2, 3]
---

# fn:map-for-key

<span class="ref-badge ref-complete">Complete</span>

Returns the whole index of an `xsl:key` as a map, from each key value to the nodes indexed under it, for a document or a subtree. New in XSLT 4.0.

- **Specification:** [XSLT 4.0, Keys](https://qt4cg.org/specifications/xslt-40/Overview.html#func-map-for-key)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:map-for-key(
  $key-name as (xs:string | xs:QName),
  $top as (document-node() | element())? := /
) as map(xs:anyAtomicType, node()*)
```

## When to use it

Use it when you need the keys themselves, not one lookup: to list every value, count the nodes per value, or pass the index to a function. `map-for-key('k')($v)` is the same as `key('k', $v)`.

## Examples

### Every author and their books

With this document as the context item:

```xml
<library><book id="b1" author="ann"/><book id="b2" author="bob"/><book id="b3" author="ann"/><loan book="b3"/><loan book="b9"/></library>
```

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:map="http://www.w3.org/2005/xpath-functions/map">
  <xsl:output method="text"/>
  <xsl:key name="by-author" match="book" use="@author"/>
  <xsl:template match="/">
    <xsl:value-of select="map:for-each(map-for-key('by-author'), fn($author, $books) { $author || '=' || count($books) })"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
ann=2 bob=1
```

### A lookup in the map

With this document as the context item:

```xml
<library><book id="b1" author="ann"/><book id="b2" author="bob"/><book id="b3" author="ann"/><loan book="b3"/><loan book="b9"/></library>
```

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:key name="by-author" match="book" use="@author"/>
  <xsl:template match="/">
    <xsl:value-of select="map-for-key('by-author')('ann')/@id"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
b1 b3
```

## Notes

- The order of the map's entries is not defined; sort the keys when the order matters. The key must use the codepoint collation and not be `composite="yes"`.

## Conformance

- **W3C XSLT 4.0 test suite** (`map-for-key`): 8 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:key](/reference/fn/key), [map:keys](/reference/map/keys), [map:for-each](/reference/map/for-each)
