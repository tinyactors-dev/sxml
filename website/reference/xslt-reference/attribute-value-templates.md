---
title: "Attribute value templates"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"xml\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <report orders=\"{count(orders\/order)}\"\/>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# Attribute value templates

Interpolate an XPath result inside an attribute that accepts a template, including an ordinary attribute on a literal result element.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `{expression}` | Evaluate the expression and insert its string result. An XSLT instruction attribute such as select already takes an XPath expression directly. |
| <code v-pre>{{ and }}</code> | Write a literal opening or closing brace. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
<report orders="3"/>
```

:::

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#attribute-value-templates)

[Back to the XSLT language reference](/reference/xslt-reference/)
