---
title: "xs:unsignedLong"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:unsignedLong\"\/>\n<\/xs:schema>","inputXml":"<value>18446744073709551615<\/value>","inlineResources":{}}
const otherXml = "<value>18446744073709551616<\/value>"
</script>

# xs:unsignedLong

Validate an integer in the unsigned 64-bit range.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:unsignedLong` for values from zero through 18446744073709551615, for example a counter shared with a 64-bit unsigned protocol.

## Try it

Test the exact upper bound and the first value above it.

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

W3C XSD 1.1 Datatypes · [3.4.21 unsignedLong](/reference/standards/xsd-1.1/datatypes#unsignedLong)
