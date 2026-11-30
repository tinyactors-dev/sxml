---
title: "xs:IDREF"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"page\"><xs:complexType>\n    <xs:attribute name=\"id\" type=\"xs:ID\" use=\"required\"\/>\n    <xs:attribute name=\"target\" type=\"xs:IDREF\" use=\"required\"\/>\n  <\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<page id=\"p1\" target=\"p1\"\/>","inlineResources":{}}
const otherXml = "<page id=\"p1\" target=\"missing\"\/>"
</script>

# xs:IDREF

Reference an ID in the same validation scope.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:IDREF` to model a pointer to an `xs:ID`. Validate the common ancestor containing both the declaration and the reference.

## Try it

The target `p1` exists in the passing preset. The other preset points at `missing`.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`pattern`](/reference/xsd-reference/pattern), [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`length`](/reference/xsd-reference/length), [`minLength`](/reference/xsd-reference/minLength), [`maxLength`](/reference/xsd-reference/maxLength), [`enumeration`](/reference/xsd-reference/enumeration), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | false |
| bounded | false |
| cardinality | countably infinite |
| numeric | false |

W3C XSD 1.1 Datatypes · [3.4.9 IDREF](/reference/standards/xsd-1.1/datatypes#IDREF)
