---
title: "xs:IDREFS"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"pages\"><xs:complexType><xs:sequence>\n    <xs:element name=\"page\" maxOccurs=\"unbounded\"><xs:complexType>\n      <xs:attribute name=\"id\" type=\"xs:ID\" use=\"required\"\/>\n    <\/xs:complexType><\/xs:element>\n  <\/xs:sequence><xs:attribute name=\"targets\" type=\"xs:IDREFS\" use=\"required\"\/>\n  <\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<pages targets=\"p1 p2\"><page id=\"p1\"\/><page id=\"p2\"\/><\/pages>","inlineResources":{}}
const otherXml = "<pages targets=\"p1 missing\"><page id=\"p1\"\/><page id=\"p2\"\/><\/pages>"
</script>

# xs:IDREFS

Reference a nonempty list of IDs.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:IDREFS` when one attribute contains several whitespace-separated references. Every item is checked against the IDs available in the validation scope.

## Try it

Both references in the passing sample resolve. The other sample changes only the second reference.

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

W3C XSD 1.1 Datatypes · [3.4.10 IDREFS](/reference/standards/xsd-1.1/datatypes#IDREFS)
