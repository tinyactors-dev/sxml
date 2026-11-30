---
title: fn:current-merge-key
outline: [2, 3]
---

# fn:current-merge-key

<span class="ref-badge ref-complete">Complete</span>

Returns the merge key of the group an `xsl:merge-action` is processing, as a flat sequence of atomic items: one per `xsl:merge-key` when each key is a single value. XSLT only.

- **Specification:** [XSLT 4.0, The Current Merge Group and Key](https://qt4cg.org/specifications/xslt-40/Overview.html#func-current-merge-key)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:current-merge-key() as xs:anyAtomicType*
```

## When to use it

Use it to label the output of each merge group, as `current-grouping-key` does for `xsl:for-each-group`. When a merge key may be empty or hold several values, the flat sequence loses where one key ends; use `current-merge-key-array` then.

## Examples

### The key of each group

With this document as the context item:

```xml
<stock><warehouse><item sku="A1" qty="3"/><item sku="C3" qty="1"/></warehouse><shop><item sku="A1" qty="2"/><item sku="B2" qty="4"/></shop></stock>
```

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:merge>
      <xsl:merge-source select="stock/warehouse/item">
        <xsl:merge-key select="@sku"/>
      </xsl:merge-source>
      <xsl:merge-source select="stock/shop/item">
        <xsl:merge-key select="@sku"/>
      </xsl:merge-source>
      <xsl:merge-action>
        <xsl:value-of select="current-merge-key()"/>
        <xsl:text> </xsl:text>
      </xsl:merge-action>
    </xsl:merge>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
A1 B2 C3 
```

### Two merge keys

With this document as the context item:

```xml
<sales><sale region="eu" year="2025" amount="3"/><sale region="eu" year="2025" amount="4"/><sale region="eu" year="2026" amount="1"/><sale region="us" year="2025" amount="9"/></sales>
```

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:merge>
      <xsl:merge-source select="sales/sale">
        <xsl:merge-key select="@region"/>
        <xsl:merge-key select="@year"/>
      </xsl:merge-source>
      <xsl:merge-action>
        <xsl:value-of select="current-merge-key()" separator="/"/>
        <xsl:text>;</xsl:text>
      </xsl:merge-action>
    </xsl:merge>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
eu/2025;eu/2026;us/2025;
```

### Outside a merge action

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="current-merge-key()"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` reports `err:XTDE3510`.

## Notes

- The key is taken from the first item of the group, atomized, with untyped values as `xs:string`.

## Conformance

- **W3C XSLT 4.0 test suite** (`merge`): 115 passed, 3 failed, 0 errors, 1 wrong error codes, 1 not run

::: details Test suite discrepancies

- `merge/merge-097` (XT40, fail). The test set labels these fixtures noninteroperable because they require Saxon-specific directory collection URIs with a select query parameter.
- `merge/merge-097s` (XT40, fail). The test set labels these fixtures noninteroperable because they require Saxon-specific directory collection URIs with a select query parameter.
- `merge/merge-097sf` (XT40, fail). The test set labels these fixtures noninteroperable because they require Saxon-specific directory collection URIs with a select query parameter.

:::

## See also

[fn:current-merge-key-array](/reference/fn/current-merge-key-array), [fn:current-merge-group](/reference/fn/current-merge-group), [fn:current-grouping-key](/reference/fn/current-grouping-key)
