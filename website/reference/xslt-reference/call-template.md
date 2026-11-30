---
title: "xsl:call-template"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\"\n  xmlns:svg=\"http:\/\/www.w3.org\/2000\/svg\" exclude-result-prefixes=\"xs f svg\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:call-template name=\"label\"><xsl:with-param name=\"id\" select=\"'check'\"\/><\/xsl:call-template>\n  <\/xsl:template>\n  <xsl:template name=\"label\">\n    <xsl:param name=\"id\" required=\"yes\"\/>\n    <xsl:value-of select=\"'Icon ' || $id\"\/>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n"}
</script>

# xsl:call-template

Invoke a template by name. Use with-param to pass values while retaining the caller’s focus.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
Icon check
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | Yes | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
xsl:with-param*
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-call-template)

[Back to the XSLT language reference](/reference/xslt-reference/)
