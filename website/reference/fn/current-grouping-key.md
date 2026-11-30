---
title: fn:current-grouping-key
outline: [2, 3]
---

# fn:current-grouping-key

<span class="ref-badge ref-complete">Complete</span>

Returns the key shared by the items of the group that `xsl:for-each-group` is processing, when it groups with `group-by` or `group-adjacent`. XSLT only.

- **Specification:** [XSLT 4.0, Accessing Information about the Current Group Value](https://qt4cg.org/specifications/xslt-40/Overview.html#func-current-grouping-key)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:current-grouping-key() as xs:anyAtomicType*
```

## When to use it

Use it to label each group: a heading, a key in a summary, an attribute of a wrapper element. With `composite="yes"` the key is a sequence of values, one per key expression.

## Examples

### Runs of adjacent items

With this document as the context item:

```xml
<orders><order id="1" customer="ann"/><order id="2" customer="bob"/><order id="3" customer="bob"/></orders>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:for-each-group select="orders/order" group-adjacent="@customer">
      <xsl:value-of select="current-grouping-key()"/>
      <xsl:text>: </xsl:text>
      <xsl:value-of select="current-group()/@id" separator=","/>
      <xsl:text>; </xsl:text>
    </xsl:for-each-group>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
ann: 1; bob: 2,3; 
```

### A composite key

With this document as the context item:

```xml
<orders><order customer="ann" total="10"/><order customer="bob" total="5"/><order customer="ann" total="7"/></orders>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:for-each-group select="orders/order" group-by="@customer, @total &gt; 6" composite="yes">
      <xsl:text>(</xsl:text>
      <xsl:value-of select="current-grouping-key()"/>
      <xsl:text>)</xsl:text>
    </xsl:for-each-group>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
(ann true)(bob false)
```

### group-starting-with has no key

With this document as the context item:

```xml
<log><start/><line/></log>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:for-each-group select="log/*" group-starting-with="start">
      <xsl:value-of select="current-grouping-key()"/>
    </xsl:for-each-group>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` reports `err:XTDE1071`.

## Notes

- A template invoked from a non-streamed group body can read its grouping key.
- The key is atomized and untyped values become `xs:string`, so a key read from an attribute is a string even when it looks like a number. Outside a group, and in `group-starting-with`, `group-ending-with` and `split-when` groups, the key is absent and the call raises `XTDE1071`.

## Conformance

- **W3C XSLT 4.0 test suite** (`for-each-group`): 83 passed, 1 failed, 0 errors, 10 not run

::: details Test suite discrepancies

- `for-each-group/for-each-group-085` (XT40, fail). The XML assertion omits whitespace-only source text copied by the built-in text rule. The stylesheet declares no stripping rule.

:::

## See also

[fn:current-group](/reference/fn/current-group), [fn:current-merge-key](/reference/fn/current-merge-key)
