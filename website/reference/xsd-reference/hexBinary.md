---
title: "xs:hexBinary"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:hexBinary\"\/>\n<\/xs:schema>","inputXml":"<value>0AFF<\/value>","inlineResources":{}}
const otherXml = "<value>0AF<\/value>"
</script>

# xs:hexBinary

Decode bytes from pairs of hexadecimal digits.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:hexBinary` for short binary identifiers and fixed-size digests. Each byte needs two digits. A length facet counts decoded bytes.

## Try it

The first input contains two bytes. The failing input leaves the last byte with only one digit.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`length`](/reference/xsd-reference/length), [`minLength`](/reference/xsd-reference/minLength), [`maxLength`](/reference/xsd-reference/maxLength), [`pattern`](/reference/xsd-reference/pattern), [`enumeration`](/reference/xsd-reference/enumeration), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | false |
| bounded | false |
| cardinality | countably infinite |
| numeric | false |

W3C XSD 1.1 Datatypes · [3.3.15 hexBinary](/reference/standards/xsd-1.1/datatypes#hexBinary)
