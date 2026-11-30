---
title: "xs:long"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:long\"\/>\n<\/xs:schema>","inputXml":"<value>9223372036854775807<\/value>","inlineResources":{}}
const otherXml = "<value>9223372036854775808<\/value>"
</script>

# xs:long

Validate an integer in the signed 64-bit range.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:long` for interoperable signed integer fields with bounds from −9223372036854775808 to 9223372036854775807.

## Try it

Run the exact upper bound, then increase it by one.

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

W3C XSD 1.1 Datatypes · [3.4.16 long](/reference/standards/xsd-1.1/datatypes#long)
