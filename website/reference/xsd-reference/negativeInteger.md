---
title: "xs:negativeInteger"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:negativeInteger\"\/>\n<\/xs:schema>","inputXml":"<value>-1<\/value>","inlineResources":{}}
const otherXml = "<value>0<\/value>"
</script>

# xs:negativeInteger

Accept integers strictly below zero.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:negativeInteger` when a whole-number value must represent a strictly negative change.

## Try it

Minus one passes. Zero fails.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`fractionDigits`](/reference/xsd-reference/fractionDigits), [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`pattern`](/reference/xsd-reference/pattern), [`maxInclusive`](/reference/xsd-reference/maxInclusive), [`totalDigits`](/reference/xsd-reference/totalDigits), [`enumeration`](/reference/xsd-reference/enumeration), [`maxExclusive`](/reference/xsd-reference/maxExclusive), [`minInclusive`](/reference/xsd-reference/minInclusive), [`minExclusive`](/reference/xsd-reference/minExclusive), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | total |
| bounded | false |
| cardinality | countably infinite |
| numeric | true |

W3C XSD 1.1 Datatypes · [3.4.15 negativeInteger](/reference/standards/xsd-1.1/datatypes#negativeInteger)
