---
title: "xs:unsignedInt"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:unsignedInt\"\/>\n<\/xs:schema>","inputXml":"<value>4294967295<\/value>","inlineResources":{}}
const otherXml = "<value>4294967296<\/value>"
</script>

# xs:unsignedInt

Validate an integer in the unsigned 32-bit range.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:unsignedInt` for integers from zero through 4294967295.

## Try it

Check the upper bound, then go one past it.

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

W3C XSD 1.1 Datatypes · [3.4.22 unsignedInt](/reference/standards/xsd-1.1/datatypes#unsignedInt)
