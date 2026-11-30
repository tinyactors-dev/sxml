---
title: "xsl:for-each-group"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:for-each-group select=\"orders\/order\" group-by=\"xs:integer(@quantity) mod 2\">\n      <xsl:value-of select=\"count(current-group()) || (if (position() = last()) then '' else ' ')\"\/>\n    <\/xsl:for-each-group>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:for-each-group

Process groups rather than single items. Group by a key, adjacent keys, or group boundary patterns. Use current-group() to access the members.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
2 1
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | Yes | — |
| `group-by` | `expression` | — | — |
| `group-adjacent` | `expression` | — | — |
| `group-starting-with` | `pattern` | — | — |
| `group-ending-with` | `pattern` | — | — |
| `split-when` | `expression` | — | — |
| `merge-when` | `expression` | — | — |
| `composite` | `boolean` | — | `'no'` |
| `collation` | `AVT of uri` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
(xsl:sort*, sequence-constructor)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-for-each-group)

[Back to the XSLT language reference](/reference/xslt-reference/)
