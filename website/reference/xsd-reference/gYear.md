---
title: "xs:gYear"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:gYear\"\/>\n<\/xs:schema>","inputXml":"<value>2026<\/value>","inlineResources":{}}
const otherXml = "<value>2026-11<\/value>"
</script>

# xs:gYear

Represent a Gregorian year.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:gYear` for values such as the year of a report. The year can have more than four digits and can include a timezone.

## Try it

Try a year by itself, then supply a year and month as the invalid preset does.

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

W3C XSD 1.1 Datatypes · [3.3.11 gYear](/reference/standards/xsd-1.1/datatypes#gYear)
