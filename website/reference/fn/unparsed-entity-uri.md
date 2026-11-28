---
title: fn:unparsed-entity-uri
outline: [2, 3]
---

# fn:unparsed-entity-uri

<span class="ref-badge ref-complete">Complete</span>

Returns the absolute URI (the system identifier, resolved against the document's base URI) of an unparsed entity declared in the DTD of the context node's document, or a zero-length URI when there is none. XSLT only.

- **Specification:** [XSLT 4.0, Miscellaneous Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-unparsed-entity-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:unparsed-entity-uri($entity-name as xs:string, $doc as node() := .) as xs:anyURI
```

## When to use it

Only for documents that reference binary files the SGML way: an attribute of type `ENTITY` names an entity declared with `NDATA`, and the entity holds the file's location. Most XML today uses plain URI attributes instead.

## Examples

### Resolving ENTITY attributes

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
      <xsl:value-of select="tokenize(unparsed-entity-uri(@picture), '/')[last()]"/>
      <xsl:text> </xsl:text>
    </xsl:for-each>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
logo.png photo.png 
```

### An entity that is not declared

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
    <xsl:value-of select="string-length(unparsed-entity-uri('banner'))"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
0
```

## Notes

- The second argument names a node of another document to look in; otherwise the context node's document is used. A node in a tree whose root is not a document node, such as a parentless element, raises `XTDE1370`.

## Conformance

- **W3C XSLT 4.0 test suite** (`unparsed-entity-uri`): 12 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:unparsed-entity-public-id](/reference/fn/unparsed-entity-public-id), [fn:resolve-uri](/reference/fn/resolve-uri)
