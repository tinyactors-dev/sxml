---
title: "xsl:key"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:key name=\"order-by-id\" match=\"order\" use=\"@id\"\/>\n  <xsl:template match=\"\/\"><xsl:value-of select=\"key('order-by-id', 'B2')\/@quantity\"\/><\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# xsl:key

Declare a named index for looking up source nodes by a computed key. Retrieve them with key().

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
4
```

:::

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | Yes | — |
| `match` | `pattern` | Yes | — |
| `use` | `expression` | — | — |
| `composite` | `boolean` | — | `'no'` |
| `collation` | `uri` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-key)

[Back to the XSLT language reference](/reference/xslt-reference/)
