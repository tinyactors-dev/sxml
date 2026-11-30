---
title: "Match patterns"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\" exclude-result-prefixes=\"xs f\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:apply-templates select=\"orders\/order\"\/>\n  <\/xsl:template>\n  <xsl:template match=\"order[@id='B2']\">\n    <xsl:value-of select=\"'Matched ' || @id\"\/>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n"}
</script>

# Match patterns

Write a test for a candidate item in match, count, from, or a grouping boundary. XPath expressions used inside a pattern follow the XPath reference.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `order, *, Q{uri}order, @id, text()` | Match a name, wildcard, or supported item or node-kind test. |
| `order[condition]` | Require a predicate to succeed for a candidate. Numeric predicates in node patterns can depend on position among matching siblings. |
| `/, orders/order, orders//order` | Constrain a match by the root, parent chain or an ancestor relationship. |
| `A \| B, A union B` | Match when either subpattern matches. |
| `A intersect B, A except B` | Match both subpatterns, or match the left one and exclude items matched by the right one. |
| `.[predicate], atomic(xs:integer \| xs:decimal)` | Test any candidate item with a predicate or match atomic values by type. |
| `map {'key': ., *}, record(f:type)` | Match a map by its entries or a record by its named type. The trailing * in a map pattern allows other keys. |
| `array(.+), jnode('key', .), empty-sequence()` | Match an array’s members or a structured node by key and value pattern. Within structural patterns, ?, * and + express cardinality. |
| `doc('uri'), id('value'), element-with-id('value'), key('index','value'), root()` | Use a permitted rooted function call at the start of a pattern, subject to the grammar’s argument constraints. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
Matched B2
```

:::

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#pattern-syntax)

[Back to the XSLT language reference](/reference/xslt-reference/)
