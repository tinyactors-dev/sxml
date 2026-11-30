---
title: "xsl:map"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:variable name=\"index\" as=\"map(*)\">\n      <xsl:map><xsl:map-entry key=\"'highlight'\" select=\"orders\/order[@id='B2']\/@id\/string()\"\/><\/xsl:map>\n    <\/xsl:variable>\n    <xsl:value-of select=\"$index?highlight\"\/>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:map

Construct a map from entries supplied by its children. Each entry contributes an atomic key and a sequence of values.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
B2
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |
| `duplicates` | `expression` | — | `fn($a, $b) { error(xs:QName(err:XTDE3365)) }` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-map)

[Back to the XSLT language reference](/reference/xslt-reference/)
