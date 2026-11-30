---
title: "xs:time"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:time\"\/>\n<\/xs:schema>","inputXml":"<value>09:15:00+02:00<\/value>","inlineResources":{}}
const otherXml = "<value>09:15+02:00<\/value>"
</script>

# xs:time

Validate a clock time independent of a calendar date.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:time` for values such as a daily cutoff. Include hours, minutes, and seconds. Fractional seconds and a timezone are optional.

## Try it

The valid sample includes an offset. The failing sample leaves out seconds.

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

W3C XSD 1.1 Datatypes · [3.3.8 time](/reference/standards/xsd-1.1/datatypes#time)
