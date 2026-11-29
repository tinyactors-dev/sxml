---
title: fn:system-property
outline: [2, 3]
---

# fn:system-property

<span class="ref-badge ref-complete">Complete</span>

Returns one property of the XSLT processor as a string, by a name in the XSLT namespace such as `xsl:version` or `xsl:vendor`, or the empty string for a name it does not know. XSLT only.

- **Specification:** [XSLT 4.0, Miscellaneous Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-system-property)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:system-property($name as (xs:string | xs:QName)) as xs:string
```

## When to use it

Use it to adapt a stylesheet to the processor or to stamp the output with what made it. Yes-or-no properties such as `xsl:supports-streaming` return `"yes"` or `"no"`, as strings. In XSLT 4.0, `system-properties()` returns typed values in a map instead.

## Examples

### Version and vendor

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="system-property('xsl:version'), system-property('xsl:vendor')"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
4.0 sxml
```

### Feature checks are strings

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:if test="system-property('xsl:supports-streaming') = 'yes'">streaming</xsl:if>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
streaming
```

### An unknown property is empty, not an error

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="string-length(system-property('xsl:no-such-property'))"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
0
```

## Notes

- The name is a lexical QName or an EQName (`'Q{http://www.w3.org/1999/XSL/Transform}vendor'`).
- `xsl:version` is `4.0` even in a stylesheet that declares `version="3.0"`: it describes the processor, not the stylesheet.
- The binary-library, file-library and decimal arithmetic mode flags return `yes` or `no`.

## Conformance

- **W3C XSLT 4.0 test suite** (`system-property`): 23 passed, 0 failed, 0 errors, 6 not run
- **Declared type:** parameter $name: the specification declares (xs:string | xs:QName), sxml xs:anyAtomicType

## See also

[fn:available-system-properties](/reference/fn/available-system-properties), [fn:system-properties](/reference/fn/system-properties), [fn:function-available](/reference/fn/function-available), [fn:element-available](/reference/fn/element-available)
