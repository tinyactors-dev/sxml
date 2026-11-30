---
title: "xs:dateTimeStamp"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:dateTimeStamp\"\/>\n<\/xs:schema>","inputXml":"<value>2026-11-30T09:15:00Z<\/value>","inlineResources":{}}
const otherXml = "<value>2026-11-30T09:15:00<\/value>"
</script>

# xs:dateTimeStamp

Validate a timestamp whose timezone is required.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:dateTimeStamp` for interchange values that identify an instant. The type restricts `xs:dateTime` with the `explicitTimezone` facet.

## Try it

Both samples have the same date and clock time. The one with `Z` supplies its timezone.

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

W3C XSD 1.1 Datatypes · [3.4.28 dateTimeStamp](/reference/standards/xsd-1.1/datatypes#dateTimeStamp)
