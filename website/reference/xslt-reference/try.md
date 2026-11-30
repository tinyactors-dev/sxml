---
title: "xsl:try"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:try>\n      <xsl:sequence select=\"error()\"\/>\n      <xsl:catch><xsl:text>Fallback<\/xsl:text><\/xsl:catch>\n    <\/xsl:try>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:try

Evaluate a protected sequence constructor and handle matching dynamic errors with xsl:catch.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
Fallback
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |
| `rollback-output` | `boolean` | — | `'yes'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
(sequence-constructor, xsl:catch, (xsl:catch | xsl:fallback)*)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-try)

[Back to the XSLT language reference](/reference/xslt-reference/)
