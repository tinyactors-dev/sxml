---
title: "xs:ENTITY"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"asset\"><xs:complexType>\n    <xs:attribute name=\"entity\" type=\"xs:ENTITY\" use=\"required\"\/>\n  <\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<!DOCTYPE asset [\n  <!NOTATION png SYSTEM \"image\/png\">\n  <!ENTITY logo SYSTEM \"logo.png\" NDATA png>\n]>\n<asset entity=\"logo\"\/>","inlineResources":{}}
const otherXml = "<!DOCTYPE asset [\n  <!NOTATION png SYSTEM \"image\/png\">\n  <!ENTITY logo SYSTEM \"logo.png\" NDATA png>\n]>\n<asset entity=\"missing\"\/>"
</script>

# xs:ENTITY

Name an unparsed entity declared in the document's DTD.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:ENTITY` for a named external object declared with `NDATA` in a DTD. The value is the declaration's name. The declaration alone is enough for the schema check.

## Try it

The first document declares `logo`. The second refers to an entity absent from its declarations.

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

W3C XSD 1.1 Datatypes · [3.4.11 ENTITY](/reference/standards/xsd-1.1/datatypes#ENTITY)
