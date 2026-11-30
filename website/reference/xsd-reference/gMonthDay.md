---
title: "xs:gMonthDay"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:gMonthDay\"\/>\n<\/xs:schema>","inputXml":"<value>--04-30<\/value>","inlineResources":{}}
const otherXml = "<value>--04-31<\/value>"
</script>

# xs:gMonthDay

Represent a recurring month and day.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:gMonthDay` for an anniversary or an annual deadline without a year. Write two leading hyphens followed by the month and day.

## Try it

April 30 passes. April 31 is outside the calendar.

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

W3C XSD 1.1 Datatypes · [3.3.12 gMonthDay](/reference/standards/xsd-1.1/datatypes#gMonthDay)
