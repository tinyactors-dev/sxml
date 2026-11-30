---
title: "xsl:analyze-string"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:analyze-string select=\"'12 cm'\" regex=\"[0-9]+\">\n      <xsl:matching-substring><xsl:value-of select=\"'[' || . || ']'\"\/><\/xsl:matching-substring>\n      <xsl:non-matching-substring><xsl:value-of select=\".\"\/><\/xsl:non-matching-substring>\n    <\/xsl:analyze-string>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:analyze-string

Process regular-expression matches and the substrings between matches using separate sequence constructors.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
[12] cm
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | Yes | — |
| `regex` | `AVT of string` | — | — |
| `flags` | `AVT of string` | — | `''` |
| `compiled-regex` | `expression` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
(xsl:matching-substring?, xsl:non-matching-substring?, xsl:fallback*)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-analyze-string)

[Back to the XSLT language reference](/reference/xslt-reference/)
