---
title: "xs:normalizedString"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"label\"><xs:simpleType>\n    <xs:restriction base=\"xs:normalizedString\">\n      <xs:enumeration value=\"Tea  Shop\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<label>Tea&#x9; Shop<\/label>","inlineResources":{}}
const otherXml = "<label>Tea Shop<\/label>"
</script>

# xs:normalizedString

Replace tabs and line breaks with spaces.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:normalizedString` when a value should preserve runs of spaces while normalizing tabs, carriage returns, and newlines to individual spaces.

## Try it

The enumeration expects two spaces between the names. A tab followed by a space becomes two spaces and passes. A single space fails.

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

W3C XSD 1.1 Datatypes · [3.4.1 normalizedString](/reference/standards/xsd-1.1/datatypes#normalizedString)
