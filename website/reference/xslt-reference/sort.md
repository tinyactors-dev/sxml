---
title: "xsl:sort"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:for-each select=\"orders\/order\">\n      <xsl:sort select=\"xs:integer(@quantity)\" order=\"descending\"\/>\n      <xsl:value-of select=\"@id || (if (position() lt last()) then ' ' else '')\"\/>\n    <\/xsl:for-each>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:sort

Define a sort key for the enclosing sort-capable instruction. Put keys ahead of the processing body, with the primary key first.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
B2 C3 A1
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |
| `lang` | `AVT of language` | — | — |
| `order` | `AVT of ascending \| descending` | — | `'ascending'` |
| `collation` | `AVT of uri` | — | — |
| `stable` | `AVT of boolean` | — | `'yes'` |
| `case-order` | `AVT of upper-first \| lower-first` | — | — |
| `data-type` | `AVT of text \| number \| eqname` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:apply-templates`](/reference/xslt-reference/apply-templates), [`xsl:for-each`](/reference/xslt-reference/for-each), [`xsl:for-each-group`](/reference/xslt-reference/for-each-group), [`xsl:perform-sort`](/reference/xslt-reference/perform-sort)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-sort)

[Back to the XSLT language reference](/reference/xslt-reference/)
