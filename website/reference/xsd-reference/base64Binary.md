---
title: "xs:base64Binary"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:base64Binary\"\/>\n<\/xs:schema>","inputXml":"<value>SGk=<\/value>","inlineResources":{}}
const otherXml = "<value>SG?=<\/value>"
</script>

# xs:base64Binary

Decode Base64 text into bytes.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:base64Binary` for binary data embedded in XML. Its length facets count bytes after decoding. The final group has padding when the byte count requires it.

## Try it

`SGk=` encodes the two bytes of “Hi”. Replace a Base64 character with `?` to see a validation error.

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

W3C XSD 1.1 Datatypes · [3.3.16 base64Binary](/reference/standards/xsd-1.1/datatypes#base64Binary)
