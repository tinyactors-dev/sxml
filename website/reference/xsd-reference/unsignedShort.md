---
title: "xs:unsignedShort"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:unsignedShort\"\/>\n<\/xs:schema>","inputXml":"<value>65535<\/value>","inlineResources":{}}
const otherXml = "<value>65536<\/value>"
</script>

# xs:unsignedShort

Validate an integer in the unsigned 16-bit range.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:unsignedShort` for values from zero through 65535, such as a field defined as unsigned and 16 bits wide.

## Try it

The passing preset is at the upper bound. The invalid preset exceeds it by one.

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

W3C XSD 1.1 Datatypes · [3.4.23 unsignedShort](/reference/standards/xsd-1.1/datatypes#unsignedShort)
