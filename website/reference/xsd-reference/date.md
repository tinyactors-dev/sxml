---
title: "xs:date"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"due\" type=\"xs:date\"\/>\n<\/xs:schema>","inputXml":"<due>2024-02-29<\/due>","inlineResources":{}}
const otherXml = "<due>2025-02-29<\/due>"
</script>

# xs:date

Validate a calendar date with an optional timezone.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:date` when you need a Gregorian calendar day, such as a due date. A date can end with `Z` or a timezone offset. Calendar rules apply, including leap years.

## Try it

The valid input uses a leap day. The invalid preset changes only the year. Try appending `Z` to the valid date.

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

W3C XSD 1.1 Datatypes · [3.3.9 date](/reference/standards/xsd-1.1/datatypes#date)
