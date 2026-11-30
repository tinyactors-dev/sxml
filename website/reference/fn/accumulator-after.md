---
title: fn:accumulator-after
outline: [2, 3]
---

# fn:accumulator-after

<span class="ref-badge ref-complete">Complete</span>

Returns the value an `xsl:accumulator` has when the document traversal leaves the context node, after all its descendants were visited. XSLT only.

- **Specification:** [XSLT 4.0, Accumulators](https://qt4cg.org/specifications/xslt-40/Overview.html#func-accumulator-after)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:accumulator-after($name as (xs:string | xs:QName)) as item()*
```

## When to use it

Use it for totals over a subtree: the paragraphs of a chapter are `accumulator-after('paras') - accumulator-before('paras')`.

## Examples

### Paragraphs per chapter

With this document as the context item:

```xml
<book><chapter><title>A</title><para/><para/></chapter><chapter><title>B</title><para/></chapter></book>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:accumulator name="paras" initial-value="0">
    <xsl:accumulator-rule match="para" select="$value + 1"/>
  </xsl:accumulator>
  <xsl:mode use-accumulators="paras"/>
  <xsl:template match="chapter">
    <xsl:value-of select="title"/>
    <xsl:text>: </xsl:text>
    <xsl:value-of select="accumulator-after('paras') - accumulator-before('paras')"/>
    <xsl:text>; </xsl:text>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
A: 2; B: 1; 
```

### Rules for the start and the end of a node

With this document as the context item:

```xml
<book><chapter><title>A</title><para/><para/></chapter><chapter><title>B</title><para/></chapter></book>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:accumulator name="depth" initial-value="0">
    <xsl:accumulator-rule match="*" phase="start" select="$value + 1"/>
    <xsl:accumulator-rule match="*" phase="end" select="$value - 1"/>
  </xsl:accumulator>
  <xsl:mode use-accumulators="#all"/>
  <xsl:template match="/">
    <xsl:value-of select="//title[1] ! (accumulator-before('depth'), accumulator-after('depth'))"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
3 2 3 2
```

## Notes

- The rules with `phase="end"` (the default is `start`) run when the traversal leaves a node, so they change `accumulator-after` of that node but not its `accumulator-before`.

## Conformance

- **W3C XSLT 4.0 test suite** (`accumulator`): 106 passed, 2 failed, 0 errors, 1 wrong error codes, 0 not run

::: details Test suite discrepancies

- `accumulator/accumulator-054` (XT40, fail). The expected XML omits whitespace-only text copied from the input. The accumulator values and attributes agree.
- `accumulator/accumulator-073` (XT40, fail). XSLT 4.0 §19.2 makes accumulators applicable to the initial selection through the initial mode's use-accumulators. The fixture omits that declaration and copying preserves the source tree's applicability.

:::

## See also

[fn:accumulator-before](/reference/fn/accumulator-before)
