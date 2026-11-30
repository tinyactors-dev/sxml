---
title: "xsl:apply-templates"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:apply-templates select=\"orders\/order\" mode=\"label\"\/>\n  <\/xsl:template>\n  <xsl:template match=\"order\" mode=\"label\">\n    <xsl:value-of select=\"@id || (if (position() lt last()) then ' ' else '')\"\/>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:apply-templates

Select items, then let XSLT choose matching template rules in the requested mode. With the default selection, process the context node’s children.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
A1 B2 C3
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |
| `mode` | `token` | — | — |
| `separator` | `AVT of string` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
(xsl:sort | xsl:with-param)*
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-apply-templates)

[Back to the XSLT language reference](/reference/xslt-reference/)
