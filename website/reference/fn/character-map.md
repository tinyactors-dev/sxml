---
title: fn:character-map
outline: [2, 3]
---

# fn:character-map

<span class="ref-badge ref-complete">Complete</span>

Returns the mappings of an `xsl:character-map` declared in the stylesheet as a map from each character to its replacement string, ready for the `use-character-maps` parameter of `serialize`; the empty sequence if there is no map of that name. New in XSLT 4.0.

- **Specification:** [XSLT 4.0, The character-map function](https://qt4cg.org/specifications/xslt-40/Overview.html#func-character-map)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:character-map($name as xs:QName) as map(xs:string, xs:string)?
```

## When to use it

Character maps write characters as text that the serializer would otherwise escape, such as the `<%` delimiters of a template language. `xsl:output use-character-maps` applies a map to the principal result; this function lets `serialize` apply the same map to a value inside the stylesheet.

## Examples

### The same map for serialize

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:character-map name="jsp">
    <xsl:output-character character="«" string="&lt;%"/>
    <xsl:output-character character="»" string="%&gt;"/>
  </xsl:character-map>
  <xsl:template match="/">
    <xsl:variable name="page"><p>«= name »</p></xsl:variable>
    <xsl:value-of select="serialize($page, { 'use-character-maps': character-map(#jsp) })"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
<p><%= name %></p>
```

### Looking up one character, and a map that is not there

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:character-map name="jsp">
    <xsl:output-character character="«" string="&lt;%"/>
  </xsl:character-map>
  <xsl:template match="/">
    <xsl:value-of select="character-map(#jsp)('«'), empty(character-map(#other))"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
<% true
```

## Notes

- The argument is an `xs:QName`, most simply a QName literal such as `#jsp`, not a string.

## Conformance

- **Test suite:** no test set is named for this function

## See also

[fn:serialize](/reference/fn/serialize)
