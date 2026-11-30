---
title: "xsl:attribute"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"xml\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <report><xsl:attribute name=\"order-count\" select=\"count(orders\/order)\"\/><\/report>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:attribute

Construct an attribute with a computed name or value. Add attributes before child content in the receiving element.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
<report order-count="3"/>
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `AVT of qname` | Yes | — |
| `namespace` | `AVT of uri` | — | — |
| `select` | `expression` | — | — |
| `separator` | `AVT of string` | — | — |
| `type` | `eqname` | — | — |
| `validation` | `strict \| lax \| preserve \| strip` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:attribute-set`](/reference/xslt-reference/attribute-set), sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-attribute)

[Back to the XSLT language reference](/reference/xslt-reference/)
