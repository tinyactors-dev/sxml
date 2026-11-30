---
title: "xsl:mode"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\"\n  xmlns:svg=\"http:\/\/www.w3.org\/2000\/svg\" exclude-result-prefixes=\"xs f svg\">\n  <xsl:output method=\"xml\" omit-xml-declaration=\"yes\"\/>\n  <xsl:mode on-no-match=\"shallow-copy\"\/>\n  <xsl:strip-space elements=\"*\"\/>\n  <xsl:template match=\"svg:symbol\"\/>\n<\/xsl:stylesheet>","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n"}
</script>

# xsl:mode

Configure a set of template rules. Use on-no-match to choose the built-in behavior for items that have no matching explicit rule.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
<svg xmlns="http://www.w3.org/2000/svg"/>
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | — | — |
| `as` | `sequence-type` | — | `'item()*'` |
| `streamable` | `boolean` | — | `'no'` |
| `use-accumulators` | `tokens` | — | `''` |
| `on-no-match` | `deep-copy \| shallow-copy \| deep-skip \| shallow-skip \| text-only-copy \| fail` | — | `'text-only-copy'` |
| `on-multiple-match` | `use-last \| fail` | — | `'use-last'` |
| `warning-on-no-match` | `boolean` | — | — |
| `warning-on-multiple-match` | `boolean` | — | — |
| `typed` | `string` | — | `'unspecified'` |
| `copy-namespaces` | `boolean` | — | `'yes'` |
| `visibility` | `public \| private \| final` | — | `'private'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
(xsl:template*)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-mode)

[Back to the XSLT language reference](/reference/xslt-reference/)
