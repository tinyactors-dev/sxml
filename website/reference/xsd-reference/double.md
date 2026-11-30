---
title: "xs:double"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:double\"\/>\n<\/xs:schema>","inputXml":"<value>6.02214076E23<\/value>","inlineResources":{}}
const otherXml = "<value>6.02214076D23<\/value>"
</script>

# xs:double

Validate a double-precision binary floating-point number.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:double` for IEEE 754 binary64 values. It supports exponent notation and special values, with more precision and a wider range than `xs:float`.

## Try it

Run the exponent sample. Change the exponent marker back from `D` to `E` in the failing input.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`pattern`](/reference/xsd-reference/pattern), [`enumeration`](/reference/xsd-reference/enumeration), [`maxInclusive`](/reference/xsd-reference/maxInclusive), [`maxExclusive`](/reference/xsd-reference/maxExclusive), [`minInclusive`](/reference/xsd-reference/minInclusive), [`minExclusive`](/reference/xsd-reference/minExclusive), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | partial |
| bounded | true |
| cardinality | finite |
| numeric | true |

W3C XSD 1.1 Datatypes · [3.3.5 double](/reference/standards/xsd-1.1/datatypes#double)
