---
title: "xsl:element"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"xml\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:element name=\"{'report'}\"><xsl:value-of select=\"count(orders\/order)\"\/><\/xsl:element>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:element

Construct an element whose name is computed at run time. Use a literal result element when its name is known in the stylesheet.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
<report>3</report>
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `AVT of qname` | Yes | — |
| `namespace` | `AVT of uri` | — | — |
| `inherit-namespaces` | `boolean` | — | `'yes'` |
| `use-attribute-sets` | `eqnames` | — | `''` |
| `type` | `eqname` | — | — |
| `validation` | `strict \| lax \| preserve \| strip` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-element)

[Back to the XSLT language reference](/reference/xslt-reference/)
