---
title: "Match patterns"
---

<script setup>
const example = {"engine":"xslt","program":"<xsl:stylesheet version=\"4.0\"\n  xmlns:xsl=\"http:\/\/www.w3.org\/1999\/XSL\/Transform\"\n  xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\"\n  xmlns:f=\"urn:reference:examples\"\n  xmlns:svg=\"http:\/\/www.w3.org\/2000\/svg\" exclude-result-prefixes=\"xs f svg\">\n  <xsl:output method=\"text\" omit-xml-declaration=\"yes\"\/>\n  <xsl:strip-space elements=\"*\"\/>\n  <xsl:template match=\"\/\">\n    <xsl:apply-templates select=\"svg:svg\/svg:symbol\"\/>\n  <\/xsl:template>\n  <xsl:template match=\"svg:symbol[@id='check']\">\n    <xsl:value-of select=\"'Matched ' || @id\"\/>\n  <\/xsl:template>\n<\/xsl:stylesheet>","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n"}
</script>

# Match patterns

Write a test for a candidate item in match, count, from, or a grouping boundary. XPath expressions used inside a pattern follow the XPath reference.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `svg:symbol, *, Q{uri}symbol, @id, text()` | Match a name, wildcard, or supported item or node-kind test. |
| `svg:symbol[condition]` | Require a predicate to succeed for a candidate. Numeric predicates in node patterns can depend on position among matching siblings. |
| `/, svg:svg/svg:symbol, svg:svg//svg:symbol` | Constrain a match by the root, parent chain or an ancestor relationship. |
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
Matched check
```

:::

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#pattern-syntax)

[Back to the XSLT language reference](/reference/xslt-reference/)
