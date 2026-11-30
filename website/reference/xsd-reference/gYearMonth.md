---
title: "xs:gYearMonth"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:gYearMonth\"\/>\n<\/xs:schema>","inputXml":"<value>2026-11<\/value>","inlineResources":{}}
const otherXml = "<value>2026-13<\/value>"
</script>

# xs:gYearMonth

Represent one month of a specific Gregorian year.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:gYearMonth` for a reporting month or an expiry period. It carries a year and a month and can include a timezone offset.

## Try it

Check the billing month, then try the invalid thirteenth month.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`explicitTimezone`](/reference/xsd-reference/explicitTimezone), [`pattern`](/reference/xsd-reference/pattern), [`enumeration`](/reference/xsd-reference/enumeration), [`maxInclusive`](/reference/xsd-reference/maxInclusive), [`maxExclusive`](/reference/xsd-reference/maxExclusive), [`minInclusive`](/reference/xsd-reference/minInclusive), [`minExclusive`](/reference/xsd-reference/minExclusive), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | partial |
| bounded | false |
| cardinality | countably infinite |
| numeric | false |

W3C XSD 1.1 Datatypes · [3.3.10 gYearMonth](/reference/standards/xsd-1.1/datatypes#gYearMonth)
