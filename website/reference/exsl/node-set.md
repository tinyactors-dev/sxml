---
title: exsl:node-set
outline: [2, 3]
---

# exsl:node-set

<span class="ref-badge ref-complete">Complete</span>

Turns a variable's value into nodes an XSLT 1.0 stylesheet can navigate. sxml has no result tree fragments, so it returns its argument unchanged.

- **Defined by:** [EXSLT Common](https://exslt.org/exsl/) (an sxml extension)
- **Namespace:** `http://exslt.org/common`
- **Available in:** XSLT

## Signature

```xquery
exsl:node-set($object as item()*) as item()*
```

## When to use it

Only for running XSLT 1.0 stylesheets written for processors that needed it. In XSLT 2.0 and later a temporary tree is a document node already: write `$tree/item`, not `exsl:node-set($tree)/item`.

## Examples

### Navigating a temporary tree in an XSLT 1.0 stylesheet

The stylesheet:

```xml
<xsl:stylesheet version="1.0"
    xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:exsl="http://exslt.org/common">
  <xsl:output method="text"/>
  <xsl:variable name="lines">
    <line price="3"/>
    <line price="4"/>
  </xsl:variable>
  <xsl:template match="/">
    <xsl:value-of select="sum(exsl:node-set($lines)/line/@price)"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
7
```

## Notes

- The `exsl` functions exist in XSLT only; XPath and XQuery have no use for them.

## Conformance


## See also

[exsl:object-type](/reference/exsl/object-type)
