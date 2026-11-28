---
title: fn:unparsed-entity-public-id
outline: [2, 3]
---

# fn:unparsed-entity-public-id

<span class="ref-badge ref-complete">Complete</span>

Returns the public identifier of an unparsed entity declared in the DTD of the context node's document, or the empty string when the entity has none or does not exist. XSLT only.

- **Specification:** [XSLT 4.0, Miscellaneous Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-unparsed-entity-public-id)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:unparsed-entity-public-id($entity-name as xs:string, $doc as node() := .) as xs:string
```

## When to use it

The companion of `unparsed-entity-uri` for entities declared with `PUBLIC`: a catalog-based system can map the public identifier to a local copy of the resource.

## Examples

### Only entities declared PUBLIC have one

With this document as the context item:

```xml
<!DOCTYPE catalog [
  <!NOTATION png SYSTEM "image/png">
  <!ENTITY logo SYSTEM "logo.png" NDATA png>
  <!ENTITY photo PUBLIC "-//Example//Photo//EN" "photo.png" NDATA png>
  <!ATTLIST product picture ENTITY #IMPLIED>
]>
<catalog><product picture="logo"/><product picture="photo"/></catalog>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:for-each select="//product">
      <xsl:text>[</xsl:text>
      <xsl:value-of select="unparsed-entity-public-id(@picture)"/>
      <xsl:text>]</xsl:text>
    </xsl:for-each>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
[][-//Example//Photo//EN]
```

## Notes

- The result is an `xs:string`, never the empty sequence: an undeclared entity and one with only a system identifier both give `""`.

## Conformance

- **Test suite:** no test set is named for this function

## See also

[fn:unparsed-entity-uri](/reference/fn/unparsed-entity-uri)
