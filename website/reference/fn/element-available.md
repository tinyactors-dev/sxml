---
title: fn:element-available
outline: [2, 3]
---

# fn:element-available

<span class="ref-badge ref-complete">Complete</span>

Tells whether the processor implements an XSLT element, such as `xsl:for-each-group`, or an extension instruction of a given name. XSLT only.

- **Specification:** [XSLT 4.0, Extension Instructions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-element-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:element-available($name as (xs:string | xs:QName)) as xs:boolean
```

## When to use it

Use it in `use-when` to choose between a newer instruction and a fallback, so a stylesheet runs on older processors too. Within an instruction, `xsl:fallback` does the same job.

## Examples

### XSLT elements and an unknown extension

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:my="urn:example:extensions">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="element-available('xsl:for-each-group'), element-available('xsl:switch'), element-available('xsl:no-such-instruction'), element-available('my:render')"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
true true false false
```

### Choosing code at compile time

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:switch select="2" use-when="element-available('xsl:switch')">
      <xsl:when test="2">switch</xsl:when>
    </xsl:switch>
    <xsl:text use-when="not(element-available('xsl:switch'))">choose</xsl:text>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
switch
```

## Notes

- A name with no prefix is in no namespace and gives `false`: write `xsl:for-each`, not `for-each`. Declarations such as `xsl:output` count as XSLT elements in 4.0, so they give `true` too.

## Conformance

- **Test suite:** no test set is named for this function
- **Declared type:** parameter $name: the specification declares (xs:string | xs:QName), sxml xs:anyAtomicType

## See also

[fn:function-available](/reference/fn/function-available), [fn:type-available](/reference/fn/type-available), [fn:system-property](/reference/fn/system-property)
