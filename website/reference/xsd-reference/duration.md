---
title: "xs:duration"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:duration\"\/>\n<\/xs:schema>","inputXml":"<value>P1M2DT3H<\/value>","inlineResources":{}}
const otherXml = "<value>P1M2D3H<\/value>"
</script>

# xs:duration

Represent a duration that may contain calendar and clock units.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:duration` for periods written with `P` before date units and `T` before clock units. Calendar months and elapsed seconds are separate components, so comparisons can depend on the calendar.

## Try it

`P1M2DT3H` means one month, two days, and three hours. The failing input omits the marker that introduces hours.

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

W3C XSD 1.1 Datatypes · [3.3.6 duration](/reference/standards/xsd-1.1/datatypes#duration)
