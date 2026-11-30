---
title: "xsl:template"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:apply-templates select=\"orders\"\/>\n  <\/xsl:template>\n  <xsl:template match=\"orders\">\n    <xsl:value-of select=\"'Matched ' || count(order) || ' orders'\"\/>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:template

Define a rule selected by a match pattern, a named template invoked explicitly, or both. Its body produces the template’s result.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
Matched 3 orders
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `match` | `pattern` | — | — |
| `name` | `eqname` | — | — |
| `priority` | `decimal` | — | — |
| `mode` | `tokens` | — | — |
| `as` | `sequence-type` | — | `'item()*'` |
| `visibility` | `public \| private \| final \| abstract` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform), [`xsl:override`](/reference/xslt-reference/override)

## Child content

```text
(xsl:context-item?, xsl:param*, sequence-constructor)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-template)

[Back to the XSLT language reference](/reference/xslt-reference/)
