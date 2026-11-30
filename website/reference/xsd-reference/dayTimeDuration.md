---
title: "xs:dayTimeDuration"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:dayTimeDuration\"\/>\n<\/xs:schema>","inputXml":"<value>P1DT2H<\/value>","inlineResources":{}}
const otherXml = "<value>P1M<\/value>"
</script>

# xs:dayTimeDuration

Represent a duration measured in elapsed days and seconds.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:dayTimeDuration` for timeouts or elapsed intervals. You can specify days and clock units without making the duration depend on calendar months.

## Try it

Compare one day and two hours with a period written using calendar months.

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

W3C XSD 1.1 Datatypes · [3.4.27 dayTimeDuration](/reference/standards/xsd-1.1/datatypes#dayTimeDuration)
