---
title: "Text value templates"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\"\n  xmlns:svg=\"http:\/\/www.w3.org\/2000\/svg\" exclude-result-prefixes=\"xs f svg\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:text expand-text=\"yes\">Icons: {count(svg:svg\/svg:symbol)}<\/xsl:text>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n"}
</script>

# Text value templates

With expand-text enabled, interpolate XPath results in applicable stylesheet text nodes.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `expand-text="yes"` | Enable expansion for the appropriate subtree. Use no to override inherited expansion. |
| <code v-pre>{expression}, {{, }}</code> | Interpolate an expression or escape literal braces, as in an attribute value template. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
Icons: 3
```

:::

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#text-value-templates)

[Back to the XSLT language reference](/reference/xslt-reference/)
