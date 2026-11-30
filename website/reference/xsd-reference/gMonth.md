---
title: "xs:gMonth"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:gMonth\"\/>\n<\/xs:schema>","inputXml":"<value>--12<\/value>","inlineResources":{}}
const otherXml = "<value>--13<\/value>"
</script>

# xs:gMonth

Represent a recurring month of the year.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:gMonth` for a month without a year, such as the beginning of a fiscal year. Write two leading hyphens and a two-digit month.

## Try it

Try `--12` for December and `--13` for a month outside the range.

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

W3C XSD 1.1 Datatypes · [3.3.14 gMonth](/reference/standards/xsd-1.1/datatypes#gMonth)
