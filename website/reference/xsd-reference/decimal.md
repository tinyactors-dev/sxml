---
title: "xs:decimal"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"price\" type=\"xs:decimal\"\/>\n<\/xs:schema>","inputXml":"<price>19.95<\/price>","inlineResources":{}}
const otherXml = "<price>1.995E1<\/price>"
</script>

# xs:decimal

Validate exact decimal numbers, such as amounts and rates.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:decimal` for finite base-ten numbers. `19.95`, `-2`, and `0.50` are valid spellings. Scientific notation such as `1.995E1` is outside this type. Trailing zeroes preserve the value, so `2.0` and `2.00` compare equal.

## Try it

The two presets express the same amount in different notation. Try `19.9500` after loading the invalid preset.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`totalDigits`](/reference/xsd-reference/totalDigits), [`fractionDigits`](/reference/xsd-reference/fractionDigits), [`pattern`](/reference/xsd-reference/pattern), [`enumeration`](/reference/xsd-reference/enumeration), [`maxInclusive`](/reference/xsd-reference/maxInclusive), [`maxExclusive`](/reference/xsd-reference/maxExclusive), [`minInclusive`](/reference/xsd-reference/minInclusive), [`minExclusive`](/reference/xsd-reference/minExclusive), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | total |
| bounded | false |
| cardinality | countably infinite |
| numeric | true |

W3C XSD 1.1 Datatypes · [3.3.3 decimal](/reference/standards/xsd-1.1/datatypes#decimal)
