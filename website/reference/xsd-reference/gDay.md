---
title: "xs:gDay"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:gDay\"\/>\n<\/xs:schema>","inputXml":"<value>---15<\/value>","inlineResources":{}}
const otherXml = "<value>---32<\/value>"
</script>

# xs:gDay

Represent a recurring day of the month.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:gDay` for a monthly event whose configured day is independent of the month. Separate scheduling logic decides how to handle short months.

## Try it

Try day 15, written after three hyphens. The invalid preset asks for day 32.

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

W3C XSD 1.1 Datatypes · [3.3.13 gDay](/reference/standards/xsd-1.1/datatypes#gDay)
