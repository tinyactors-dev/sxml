---
title: exsl:object-type
outline: [2, 3]
---

# exsl:object-type

<span class="ref-badge ref-complete">Complete</span>

Returns the XPath 1.0 type of a value as a string: `"string"`, `"number"`, `"boolean"`, `"node-set"`, or `"external"` for anything else.

- **Defined by:** [EXSLT Common](https://exslt.org/exsl/) (an sxml extension)
- **Namespace:** `http://exslt.org/common`
- **Available in:** XSLT

## Signature

```xquery
exsl:object-type($object as item()*) as xs:string
```

## When to use it

Only for XSLT 1.0 stylesheets that branch on the type of a parameter, such as DocBook's. In XSLT 2.0 and later, test the type directly: `$value instance of xs:string`.

## Examples

### The type of each kind of value

The stylesheet:

```xml
<xsl:stylesheet version="1.0"
    xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:exsl="http://exslt.org/common">
  <xsl:output method="text"/>
  <xsl:variable name="tree"><item/></xsl:variable>
  <xsl:template match="/">
    <xsl:value-of select="exsl:object-type('a')"/>
    <xsl:text> </xsl:text>
    <xsl:value-of select="exsl:object-type(42)"/>
    <xsl:text> </xsl:text>
    <xsl:value-of select="exsl:object-type(true())"/>
    <xsl:text> </xsl:text>
    <xsl:value-of select="exsl:object-type($tree)"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
string number boolean node-set
```

### Values XPath 1.0 has no type for

The stylesheet:

```xml
<xsl:stylesheet version="3.0"
    xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:xs="http://www.w3.org/2001/XMLSchema"
    xmlns:exsl="http://exslt.org/common">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="exsl:object-type(xs:date('2026-01-01')),
                          exsl:object-type((1, 2)),
                          exsl:object-type(())"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
external external node-set
```

## Notes

- A sequence of several atomic values, a map, an array, a function or an atomic value of another type (a date, a binary value) is `"external"`. The empty sequence is an empty node-set.
- The `exsl` functions exist in XSLT only; XPath and XQuery have no use for them.

## Conformance


## See also

[exsl:node-set](/reference/exsl/node-set)
