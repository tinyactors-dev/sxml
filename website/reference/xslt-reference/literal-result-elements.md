---
title: "Literal result elements"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"xml\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <report><count><xsl:value-of select=\"count(orders\/order)\"\/><\/count><\/report>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# Literal result elements

Write output elements directly inside the stylesheet. XSLT constructs the corresponding element and evaluates any applicable value templates.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `<report>...</report>` | Construct output with the written expanded name. Keep the element in the desired result namespace. |
| `xsl:use-attribute-sets` | Apply named sets while constructing the result element. |
| `xsl:type, xsl:validation` | Set schema-aware typing or validation where supported. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
<report><count>3</count></report>
```

:::

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#literal-result-element)

[Back to the XSLT language reference](/reference/xslt-reference/)
