---
title: "xsl:function"
---

<script setup>
import IconExercisePreview from '../../.vitepress/theme/IconExercisePreview.vue'
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\"\n  xmlns:svg=\"http:\/\/www.w3.org\/2000\/svg\" exclude-result-prefixes=\"xs f svg\">\n  <xsl:output method=\"json\" omit-xml-declaration=\"yes\"\/>\n  <xsl:function name=\"f:needs-theme\">\n    <xsl:param name=\"icon\"\/>\n    <xsl:sequence select=\"$icon\/\/svg:path[starts-with(@fill, '#')] => exists()\"\/>\n  <\/xsl:function>\n  <xsl:template match=\"\/\">\n    <xsl:sequence select=\"array {\n      svg:svg\/svg:symbol[f:needs-theme(.)]\/@id ! string(.)\n    }\"\/>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n"}
</script>

# xsl:function

Define a stylesheet function callable from XPath. Give it a namespace-qualified name and declare its parameters with xsl:param.

## Try it

<BookExercise :config="example" expanded>
  <template #preview="{ source, output }">
    <IconExercisePreview :source="source" :output="output" />
  </template>
</BookExercise>

::: details Expected result

```text
["warning"]
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | Yes | — |
| `as` | `sequence-type` | — | `'item()*'` |
| `visibility` | `public \| private \| final \| abstract` | — | `'private'` |
| `streamability` | `unclassified \| absorbing \| inspection \| filter \| shallow-descent \| deep-descent \| ascent \| eqname` | — | `'unclassified'` |
| `override-extension-function` | `boolean` | — | `'yes'` |
| `override` | `boolean` | — | `'yes'` |
| `new-each-time` | `yes \| true \| 1 \| no \| false \| 0 \| maybe` | — | — |
| `cache` | `boolean` | — | `'no'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform), [`xsl:override`](/reference/xslt-reference/override)

## Child content

```text
(xsl:param*, sequence-constructor)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-function)

[Back to the XSLT language reference](/reference/xslt-reference/)
