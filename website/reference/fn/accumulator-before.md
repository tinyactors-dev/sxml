---
title: fn:accumulator-before
outline: [2, 3]
---

# fn:accumulator-before

<span class="ref-badge ref-complete">Complete</span>

Returns the value an `xsl:accumulator` has when the document traversal reaches the context node, before its descendants are visited. XSLT only.

- **Specification:** [XSLT 4.0, Accumulators](https://qt4cg.org/specifications/xslt-40/Overview.html#func-accumulator-before)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:accumulator-before($name as (xs:string | xs:QName)) as item()*
```

## When to use it

Accumulators compute running values over a document in document order: a chapter number, a count of the paragraphs so far, the titles seen up to here. `accumulator-before` reads the value at the start of a node, `accumulator-after` at its end. In a streamed transform they replace `preceding::` axes, which cannot stream.

## Examples

### Numbering and counting so far

With this document as the context item:

```xml
<book><chapter><title>A</title><para/><para/></chapter><chapter><title>B</title><para/></chapter></book>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:accumulator name="chapter-no" initial-value="0">
    <xsl:accumulator-rule match="chapter" select="$value + 1"/>
  </xsl:accumulator>
  <xsl:accumulator name="paras" initial-value="0">
    <xsl:accumulator-rule match="para" select="$value + 1"/>
  </xsl:accumulator>
  <xsl:mode use-accumulators="#all"/>
  <xsl:template match="chapter">
    <xsl:text>Chapter </xsl:text>
    <xsl:value-of select="accumulator-before('chapter-no')"/>
    <xsl:text> starts after </xsl:text>
    <xsl:value-of select="accumulator-before('paras')"/>
    <xsl:text> paragraphs. </xsl:text>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
Chapter 1 starts after 0 paragraphs. Chapter 2 starts after 2 paragraphs. 
```

### The accumulator must apply to the document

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
  <xsl:template match="chapter">
    <xsl:value-of select="accumulator-before('paras')"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` reports `err:XTDE3362`.

## Notes

- An accumulator applies to the principal input only if the initial mode lists it: `xsl:mode use-accumulators="#all"` or its name. The default is none, so forgetting it raises `XTDE3362`. For documents read with `xsl:source-document`, use its own `use-accumulators` attribute.
- The name is a QName or a string holding one; a name no `xsl:accumulator` declares raises `XTDE3340`.

## Conformance

- **W3C XSLT 4.0 test suite** (`accumulator`): 106 passed, 2 failed, 0 errors, 1 wrong error codes, 0 not run

::: details Test suite discrepancies

- `accumulator/accumulator-054` (XT40, fail). The expected XML omits whitespace-only text copied from the input. The accumulator values and attributes agree.
- `accumulator/accumulator-073` (XT40, fail). XSLT 4.0 §19.2 makes accumulators applicable to the initial selection through the initial mode's use-accumulators. The fixture omits that declaration and copying preserves the source tree's applicability.

:::

## See also

[fn:accumulator-after](/reference/fn/accumulator-after), [fn:current](/reference/fn/current)
