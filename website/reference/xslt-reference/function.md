---
title: "xsl:function"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:function name=\"f:total\">\n    <xsl:param name=\"order\"\/>\n    <xsl:sequence select=\"xs:decimal($order\/@unit-price) * xs:integer($order\/@quantity)\"\/>\n  <\/xsl:function>\n  <xsl:template match=\"\/\">\n    <xsl:value-of select=\"f:total(orders\/order[@id='B2'])\"\/>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:function

Define a stylesheet function callable from XPath. Give it a namespace-qualified name and declare its parameters with xsl:param.

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
28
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
