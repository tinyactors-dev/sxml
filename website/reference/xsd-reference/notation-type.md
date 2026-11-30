---
title: "xs:NOTATION"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:notation name=\"svg\" public=\"image\/svg+xml\"\/>\n  <xs:notation name=\"png\" public=\"image\/png\"\/>\n  <xs:simpleType name=\"format\"><xs:restriction base=\"xs:NOTATION\">\n    <xs:enumeration value=\"svg\"\/>\n  <\/xs:restriction><\/xs:simpleType>\n  <xs:element name=\"format\" type=\"format\"\/>\n<\/xs:schema>","inputXml":"<format>svg<\/format>","inlineResources":{}}
const otherXml = "<format>png<\/format>"
</script>

# xs:NOTATION

Identify a declared notation that describes a format.

[XSD reference](/reference/xsd-reference/)

## When to use it

Define an `xs:notation`, then restrict `xs:NOTATION` with an enumeration. Use the restricted type when an instance must select from the schema's declared formats.

## Try it

The declaration and enumeration allow `svg`. Try the symbol `png`.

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

W3C XSD 1.1 Datatypes · [3.3.19 NOTATION](/reference/standards/xsd-1.1/datatypes#NOTATION)
