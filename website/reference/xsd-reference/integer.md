---
title: "xs:integer"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:integer\"\/>\n<\/xs:schema>","inputXml":"<value>-42<\/value>","inlineResources":{}}
const otherXml = "<value>-42.0<\/value>"
</script>

# xs:integer

Validate a whole number with optional sign.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:integer` when fractional values are outside the domain and the schema should impose no machine-width bound. Use one of the derived types to enforce sign or width constraints.

## Try it

Compare a signed whole number with the same number written with a decimal point.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`fractionDigits`](/reference/xsd-reference/fractionDigits), [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`pattern`](/reference/xsd-reference/pattern), [`totalDigits`](/reference/xsd-reference/totalDigits), [`enumeration`](/reference/xsd-reference/enumeration), [`maxInclusive`](/reference/xsd-reference/maxInclusive), [`maxExclusive`](/reference/xsd-reference/maxExclusive), [`minInclusive`](/reference/xsd-reference/minInclusive), [`minExclusive`](/reference/xsd-reference/minExclusive), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | total |
| bounded | false |
| cardinality | countably infinite |
| numeric | true |

W3C XSD 1.1 Datatypes · [3.4.13 integer](/reference/standards/xsd-1.1/datatypes#integer)
