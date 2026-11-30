---
title: "xsl:iterate"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:iterate select=\"orders\/order\">\n      <xsl:param name=\"total\" select=\"0\"\/>\n      <xsl:on-completion><xsl:value-of select=\"$total\"\/><\/xsl:on-completion>\n      <xsl:next-iteration>\n        <xsl:with-param name=\"total\" select=\"$total + xs:integer(@quantity)\"\/>\n      <\/xsl:next-iteration>\n    <\/xsl:iterate>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:iterate

Process a sequence while carrying explicit parameters forward between steps. Useful for running state and early exit.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
9
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | Yes | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
(xsl:param*, xsl:on-completion?, sequence-constructor)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-iterate)

[Back to the XSLT language reference](/reference/xslt-reference/)
