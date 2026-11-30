---
title: fn:document
outline: [2, 3]
---

# fn:document

<span class="ref-badge ref-complete">Complete</span>

XSLT's way to read other XML documents: takes one or more URIs (or nodes holding them) and returns their document nodes, without duplicates and in document order. `document('')` is the stylesheet itself.

- **Specification:** [XSLT 4.0, Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-document)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:document(
  $uri-sequence as item()*,
  $options as (map(*)|node())? := map{}
) as node()*
```

## When to use it

Prefer `doc` for one URI in a string. `document` earns its place when the URIs come from the input: `document(//include/@href)` resolves each `href` against the base URI of the document it appears in, not the stylesheet's, and reads them all in one call.

## Examples

### A lookup table inside the stylesheet

With this document as the context item:

```xml
<order month="3"/>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:my="urn:example:months" exclude-result-prefixes="my">
  <xsl:output method="text"/>
  <my:month n="1">January</my:month>
  <my:month n="2">February</my:month>
  <my:month n="3">March</my:month>
  <xsl:template match="order">
    <xsl:value-of select="document('')/*/my:month[@n = current()/@month]"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
March
```

### URIs taken from the input

With this document as the context item:

```xml
<catalog><include href="input.xml"/><include href="input.xml"/></catalog>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="count(document(catalog/include/@href))"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
1
```

### A file that is not there

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="count(document('missing.xml'))"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` reports `err:FODC0002`.

## Notes

- The second argument sets the base URI for relative URIs: a node (its base URI is used) or, in XSLT 4.0, an options map such as `{ 'base-uri': ... }` with the options of `doc`.
- Two URIs naming the same document give one document node: the second example reads `input.xml` twice and counts 1.

## Conformance

- **W3C XSLT 4.0 test suite** (`document`): 94 passed, 4 failed, 0 errors, 1 wrong error codes, 0 not run
- **Declared type:** parameter $options: the specification declares (map(*)|node())?, sxml (node() | map(*))?

::: details Test suite discrepancies

- `document/document-2402` (XT40, fail). This package fixture calls fn:doc. Initial template selection fails before any document retrieval. The package failure is tracked as tinyactors:sxml:44.
- `document/document-4045` (XT40, fail). Strict validation without a declaration for the document element raises FODC0014 under F&O 4.0 §17.2.1. The fixture expects a boolean result.
- `document/document-4066` (XT40, fail). Disabling schema-location hints leaves the explicitly imported bib schema in scope. The fixture expects the absence of a schema.
- `document/document-4067` (XT40, fail). The stylesheet emits the imported bibType and a literal diagnostic element. The fixture expects the output text to be 4.

:::

## See also

[fn:doc](/reference/fn/doc), [fn:doc-available](/reference/fn/doc-available), [fn:stream-available](/reference/fn/stream-available), [fn:resolve-uri](/reference/fn/resolve-uri)
