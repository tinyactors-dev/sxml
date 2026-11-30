---
title: "xsl:array"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:variable name=\"values\" as=\"array(*)\">\n      <xsl:array>\n        <xsl:array-member select=\"1 to 3\"\/>\n      <\/xsl:array>\n    <\/xsl:variable>\n    <xsl:value-of select=\"count($values?1)\"\/>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:array

Construct an array from values or explicitly constructed members. Use it when member boundaries must survive sequence flattening.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
3
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `for-each` | `expression` | — | — |
| `select` | `expression` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-array)

[Back to the XSLT language reference](/reference/xslt-reference/)
