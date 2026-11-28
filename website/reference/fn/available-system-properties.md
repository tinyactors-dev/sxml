---
title: fn:available-system-properties
outline: [2, 3]
---

# fn:available-system-properties

<span class="ref-badge ref-complete">Complete</span>

Returns the names of the system properties the XSLT processor knows, as `xs:QName` values, so that each can be read with `system-property`. XSLT only.

- **Specification:** [XSLT 4.0, Miscellaneous Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-available-system-properties)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:available-system-properties() as xs:QName*
```

## When to use it

Use it to dump the processor's properties for a diagnostic report. The QNames' prefixes are not predictable, so convert each to an EQName before passing it on: `system-property('Q{' || namespace-uri-from-QName(.) || '}' || local-name-from-QName(.))`.

## Examples

### Every property and its value

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:for-each select="available-system-properties()[local-name-from-QName(.) = ('version', 'vendor', 'supports-streaming')]">
      <xsl:value-of select="local-name-from-QName(.)"/>
      <xsl:text>=</xsl:text>
      <xsl:value-of select="system-property('Q{' || namespace-uri-from-QName(.) || '}' || local-name-from-QName(.))"/>
      <xsl:text>; </xsl:text>
    </xsl:for-each>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
version=4.0; vendor=sxml; supports-streaming=yes; 
```

### The names are QNames in the XSLT namespace

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="distinct-values(available-system-properties() ! namespace-uri-from-QName(.))"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
http://www.w3.org/1999/XSL/Transform
```

## Notes

- The order is not defined, and there are no duplicates.

## Conformance

- **W3C XSLT 4.0 test suite** (`available-system-properties`): 29 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:system-property](/reference/fn/system-property), [fn:system-properties](/reference/fn/system-properties)
