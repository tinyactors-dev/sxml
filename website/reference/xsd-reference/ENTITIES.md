---
title: "xs:ENTITIES"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"assets\"><xs:complexType>\n    <xs:attribute name=\"entities\" type=\"xs:ENTITIES\" use=\"required\"\/>\n  <\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<!DOCTYPE assets [\n  <!NOTATION png SYSTEM \"image\/png\">\n  <!ENTITY logo SYSTEM \"logo.png\" NDATA png>\n  <!ENTITY icon SYSTEM \"icon.png\" NDATA png>\n]>\n<assets entities=\"logo icon\"\/>","inlineResources":{}}
const otherXml = "<!DOCTYPE assets [\n  <!NOTATION png SYSTEM \"image\/png\">\n  <!ENTITY logo SYSTEM \"logo.png\" NDATA png>\n  <!ENTITY icon SYSTEM \"icon.png\" NDATA png>\n]>\n<assets entities=\"logo missing\"\/>"
</script>

# xs:ENTITIES

Name a nonempty list of unparsed entities.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:ENTITIES` when an attribute lists several DTD-declared unparsed entities. Values are whitespace-separated names.

## Try it

Both names resolve in the valid input. The invalid input changes only the second reference.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`minLength`](/reference/xsd-reference/minLength), [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`length`](/reference/xsd-reference/length), [`maxLength`](/reference/xsd-reference/maxLength), [`enumeration`](/reference/xsd-reference/enumeration), [`pattern`](/reference/xsd-reference/pattern), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | false |
| bounded | false |
| cardinality | countably infinite |
| numeric | false |

W3C XSD 1.1 Datatypes · [3.4.12 ENTITIES](/reference/standards/xsd-1.1/datatypes#ENTITIES)
