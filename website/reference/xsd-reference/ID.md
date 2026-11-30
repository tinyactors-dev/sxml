---
title: "xs:ID"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"items\"><xs:complexType><xs:sequence>\n    <xs:element name=\"item\" maxOccurs=\"unbounded\"><xs:complexType>\n      <xs:attribute name=\"id\" type=\"xs:ID\" use=\"required\"\/>\n    <\/xs:complexType><\/xs:element>\n  <\/xs:sequence><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<items><item id=\"a\"\/><item id=\"b\"\/><\/items>","inlineResources":{}}
const otherXml = "<items><item id=\"a\"\/><item id=\"a\"\/><\/items>"
</script>

# xs:ID

Give an element an identifier that is unique in the validation scope.

[XSD reference](/reference/xsd-reference/)

## When to use it

Declare an attribute as `xs:ID` for document-level identities. ID values have the shape of `xs:NCName`. Validate the containing document to detect duplicates.

## Try it

The valid sample has two distinct IDs. The invalid sample repeats the first ID.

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

W3C XSD 1.1 Datatypes · [3.4.8 ID](/reference/standards/xsd-1.1/datatypes#ID)
