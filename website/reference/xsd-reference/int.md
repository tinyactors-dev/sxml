---
title: "xs:int"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:int\"\/>\n<\/xs:schema>","inputXml":"<value>-2147483648<\/value>","inlineResources":{}}
const otherXml = "<value>-2147483649<\/value>"
</script>

# xs:int

Validate an integer in the signed 32-bit range.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:int` for fields exchanged with systems that use signed 32-bit integers. The range is −2147483648 through 2147483647.

## Try it

Compare the minimum with the integer immediately below it.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`fractionDigits`](/reference/xsd-reference/fractionDigits), [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`pattern`](/reference/xsd-reference/pattern), [`maxInclusive`](/reference/xsd-reference/maxInclusive), [`minInclusive`](/reference/xsd-reference/minInclusive), [`totalDigits`](/reference/xsd-reference/totalDigits), [`enumeration`](/reference/xsd-reference/enumeration), [`maxExclusive`](/reference/xsd-reference/maxExclusive), [`minExclusive`](/reference/xsd-reference/minExclusive), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | total |
| bounded | true |
| cardinality | finite |
| numeric | true |

W3C XSD 1.1 Datatypes · [3.4.17 int](/reference/standards/xsd-1.1/datatypes#int)
