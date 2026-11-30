---
title: fn:current-merge-key-array
outline: [2, 3]
---

# fn:current-merge-key-array

<span class="ref-badge ref-complete">Complete</span>

Returns the merge key of the group an `xsl:merge-action` is processing as an array, one member per `xsl:merge-key`, so each key's value stays separate even when it is empty or has several items. New in XSLT 4.0.

- **Specification:** [XSLT 4.0, The Current Merge Group and Key](https://qt4cg.org/specifications/xslt-40/Overview.html#func-current-merge-key-array)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:current-merge-key-array() as array(xs:anyAtomicType*)
```

## When to use it

Use it with several merge keys when you need them one by one: `current-merge-key-array()?1` is the first key. With a single key of one value, `current-merge-key` is simpler.

## Examples

### Each key by position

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
        <xsl:value-of select="current-merge-key-array()?1, current-merge-key-array()?2, sum(current-merge-group()/@amount)"/>
        <xsl:text>;</xsl:text>
      </xsl:merge-action>
    </xsl:merge>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
eu 2025 7;eu 2026 1;us 2025 9;
```

### Outside a merge action

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="array:size(current-merge-key-array())"
        xmlns:array="http://www.w3.org/2005/xpath-functions/array"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` reports `err:XTDE3510`.

## Conformance

- **W3C XSLT 4.0 test suite** (`merge`): 115 passed, 3 failed, 0 errors, 1 wrong error codes, 1 not run

::: details Test suite discrepancies

- `merge/merge-097` (XT40, fail). The test set labels these fixtures noninteroperable because they require Saxon-specific directory collection URIs with a select query parameter.
- `merge/merge-097s` (XT40, fail). The test set labels these fixtures noninteroperable because they require Saxon-specific directory collection URIs with a select query parameter.
- `merge/merge-097sf` (XT40, fail). The test set labels these fixtures noninteroperable because they require Saxon-specific directory collection URIs with a select query parameter.

:::

## See also

[fn:current-merge-key](/reference/fn/current-merge-key), [fn:current-merge-group](/reference/fn/current-merge-group)
