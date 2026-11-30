---
title: "xs:float"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:float\"\/>\n<\/xs:schema>","inputXml":"<value>1.25E-3<\/value>","inlineResources":{}}
const otherXml = "<value>Infinity<\/value>"
</script>

# xs:float

Validate a single-precision binary floating-point number.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:float` for measurements with IEEE 754 binary32 precision. It accepts scientific notation and the special values `INF`, `-INF`, and `NaN`. Choose `xs:decimal` when exact base-ten values matter.

## Try it

Try `1.25E-3`, then compare the spelling `INF` with the invalid preset.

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

W3C XSD 1.1 Datatypes · [3.3.4 float](/reference/standards/xsd-1.1/datatypes#float)
