---
title: "xs:nonNegativeInteger"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:nonNegativeInteger\"\/>\n<\/xs:schema>","inputXml":"<value>0<\/value>","inlineResources":{}}
const otherXml = "<value>-1<\/value>"
</script>

# xs:nonNegativeInteger

Accept zero and positive integers.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:nonNegativeInteger` for counts or indexes that can start at zero. The schema sets a lower bound of zero.

## Try it

Zero passes. Minus one fails.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`fractionDigits`](/reference/xsd-reference/fractionDigits), [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`pattern`](/reference/xsd-reference/pattern), [`minInclusive`](/reference/xsd-reference/minInclusive), [`totalDigits`](/reference/xsd-reference/totalDigits), [`enumeration`](/reference/xsd-reference/enumeration), [`maxInclusive`](/reference/xsd-reference/maxInclusive), [`maxExclusive`](/reference/xsd-reference/maxExclusive), [`minExclusive`](/reference/xsd-reference/minExclusive), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | total |
| bounded | false |
| cardinality | countably infinite |
| numeric | true |

W3C XSD 1.1 Datatypes · [3.4.20 nonNegativeInteger](/reference/standards/xsd-1.1/datatypes#nonNegativeInteger)
