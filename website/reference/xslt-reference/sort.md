---
title: "xsl:sort"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\"\n  xmlns:svg=\"http:\/\/www.w3.org\/2000\/svg\" exclude-result-prefixes=\"xs f svg\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:for-each select=\"svg:svg\/svg:symbol\">\n      <xsl:sort select=\"string-length(@id)\" order=\"descending\"\/>\n      <xsl:value-of select=\"@id || (if (position() lt last()) then ' ' else '')\"\/>\n    <\/xsl:for-each>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n"}
</script>

# xsl:sort

Define a sort key for the enclosing sort-capable instruction. Put keys ahead of the processing body, with the primary key first.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
warning search check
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
