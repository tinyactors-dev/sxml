---
title: "xs:yearMonthDuration"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:yearMonthDuration\"\/>\n<\/xs:schema>","inputXml":"<value>P1Y6M<\/value>","inlineResources":{}}
const otherXml = "<value>P1Y6M1D<\/value>"
</script>

# xs:yearMonthDuration

Represent a duration measured in calendar months.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:yearMonthDuration` for periods such as a subscription lasting one year and six months. It accepts year and month designators.

## Try it

The passing sample describes eighteen months. The invalid sample adds a day.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`pattern`](/reference/xsd-reference/pattern), [`enumeration`](/reference/xsd-reference/enumeration), [`maxInclusive`](/reference/xsd-reference/maxInclusive), [`maxExclusive`](/reference/xsd-reference/maxExclusive), [`minInclusive`](/reference/xsd-reference/minInclusive), [`minExclusive`](/reference/xsd-reference/minExclusive), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | partial |
| bounded | false |
| cardinality | countably infinite |
| numeric | false |

W3C XSD 1.1 Datatypes · [3.4.26 yearMonthDuration](/reference/standards/xsd-1.1/datatypes#yearMonthDuration)
