---
title: "xsl:mode"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"xml\" omit-xml-declaration=\"yes\"\/>\n  <xsl:mode on-no-match=\"shallow-copy\"\/>\n  <xsl:strip-space elements=\"*\"\/>\n  <xsl:template match=\"order\"\/>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:mode

Configure a set of template rules. Use on-no-match to choose the built-in behavior for items that have no matching explicit rule.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
<orders/>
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
