---
title: "xs:byte"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:byte\"\/>\n<\/xs:schema>","inputXml":"<value>-128<\/value>","inlineResources":{}}
const otherXml = "<value>-129<\/value>"
</script>

# xs:byte

Validate an integer in the signed 8-bit range.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:byte` for a signed 8-bit number from −128 through 127. Use `xs:unsignedByte` for values from 0 through 255.

## Try it

Test the minimum and the next integer below it.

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

W3C XSD 1.1 Datatypes · [3.4.19 byte](/reference/standards/xsd-1.1/datatypes#byte)
