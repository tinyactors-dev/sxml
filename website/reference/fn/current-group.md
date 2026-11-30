---
title: fn:current-group
outline: [2, 3]
---

# fn:current-group

<span class="ref-badge ref-complete">Complete</span>

Returns the items of the group that `xsl:for-each-group` is processing, in their original order. XSLT only.

- **Specification:** [XSLT 4.0, Accessing Information about the Current Group Value](https://qt4cg.org/specifications/xslt-40/Overview.html#func-current-group)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:current-group() as item()*
```

## When to use it

Inside `xsl:for-each-group`, the context item is only the first item of the group; `current-group()` gives all of them, to count, sum or process with `xsl:apply-templates`. Pair it with `current-grouping-key()` to label the group.

## Examples

### Totals per customer

With this document as the context item:

```xml
<orders><order customer="ann" total="10"/><order customer="bob" total="5"/><order customer="ann" total="7"/></orders>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:for-each-group select="orders/order" group-by="@customer">
      <xsl:value-of select="current-grouping-key(), count(current-group()), sum(current-group()/@total)"/>
      <xsl:text>;</xsl:text>
    </xsl:for-each-group>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
ann 2 17;bob 1 5;
```

### Groups that start at a marker

With this document as the context item:

```xml
<log><start/><line/><line/><start/><line/></log>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:for-each-group select="log/*" group-starting-with="start">
      <xsl:value-of select="count(current-group())"/>
      <xsl:text>;</xsl:text>
    </xsl:for-each-group>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
3;2;
```

### Outside xsl:for-each-group there is no group

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="count(current-group())"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` reports `err:XTDE1061`.

## Notes

- A template invoked from a non-streamed group body can read the current group.
- A stylesheet function called from the group body does not see the group (it raises `XTDE1061`): pass `current-group()` to it as an argument. In XQuery and plain XPath the function does not exist (`XPST0017`); XQuery's `group by` rebinds the grouped variables instead.

## Conformance

- **W3C XSLT 4.0 test suite** (`for-each-group`): 83 passed, 1 failed, 0 errors, 10 not run

::: details Test suite discrepancies

- `for-each-group/for-each-group-085` (XT40, fail). The XML assertion omits whitespace-only source text copied by the built-in text rule. The stylesheet declares no stripping rule.

:::

## See also

[fn:current-grouping-key](/reference/fn/current-grouping-key), [fn:current-merge-group](/reference/fn/current-merge-group), [fn:current](/reference/fn/current)
