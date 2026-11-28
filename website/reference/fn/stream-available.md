---
title: fn:stream-available
outline: [2, 3]
---

# fn:stream-available

<span class="ref-badge ref-complete">Complete</span>

Tells whether a document at a URI can be read with `xsl:source-document streamable="yes"`: it exists and is well-formed at least up to the end of its first start tag. XSLT only.

- **Specification:** [XSLT 4.0, The xsl:source-document instruction](https://qt4cg.org/specifications/xslt-40/Overview.html#func-stream-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:stream-available($uri as xs:string?) as xs:boolean
```

## When to use it

Use it to test for an optional large input before streaming it, the way `doc-available` guards `doc`. It checks only the start of the document, so a `true` result does not promise that the whole file is well-formed.

## Examples

### The input document, and one that is not there

With this document as the context item:

```xml
<orders><order/></orders>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="stream-available('input.xml'), stream-available('missing.xml')"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
true false
```

### A guard before streaming

With this document as the context item:

```xml
<orders><order/><order/></orders>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:if test="stream-available('input.xml')">
      <xsl:source-document href="input.xml" streamable="yes">
        <xsl:value-of select="count(orders/order)"/>
      </xsl:source-document>
    </xsl:if>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
2
```

## Notes

- A relative URI is resolved against the stylesheet's base URI, not the input document's. A file that starts well but is broken later still gives `true`; `stream-available(())` is `false`.

## Conformance

- **W3C XSLT 4.0 test suite** (`stream-available`): 6 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:doc-available](/reference/fn/doc-available), [fn:document](/reference/fn/document), [fn:doc](/reference/fn/doc)
