---
title: "xs:string"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"message\" type=\"xs:string\"\/>\n<\/xs:schema>","inputXml":"<message>  Tea and cake  <\/message>","inlineResources":{}}
const otherXml = "<message>Tea <strong>and cake<\/strong><\/message>"
</script>

# xs:string

Accept arbitrary text as a simple value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:string` for labels or messages whose whitespace is meaningful. Its whitespace rule preserves the characters the XML parser delivers.

## Try it

The text passes. The invalid preset adds a child element, which requires a complex type.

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

W3C XSD 1.1 Datatypes · [3.3.1 string](/reference/standards/xsd-1.1/datatypes#string)
