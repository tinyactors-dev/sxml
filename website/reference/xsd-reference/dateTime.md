---
title: "xs:dateTime"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:dateTime\"\/>\n<\/xs:schema>","inputXml":"<value>2026-11-30T09:15:00Z<\/value>","inlineResources":{}}
const otherXml = "<value>2026-11-30 09:15:00Z<\/value>"
</script>

# xs:dateTime

Validate a calendar date and a time of day.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:dateTime` for a timestamp whose timezone may be absent. Write a literal `T` between the date and time. Choose `xs:dateTimeStamp` when the timezone is required.

## Try it

Validate the timestamp, then replace the `T` with a space using the failing preset.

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

W3C XSD 1.1 Datatypes · [3.3.7 dateTime](/reference/standards/xsd-1.1/datatypes#dateTime)
