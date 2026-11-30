---
title: "Text value templates"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:text expand-text=\"yes\">Orders: {count(orders\/order)}<\/xsl:text>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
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
Orders: 3
```

:::

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#text-value-templates)

[Back to the XSLT language reference](/reference/xslt-reference/)
