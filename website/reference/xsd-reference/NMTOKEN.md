---
title: "xs:NMTOKEN"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:NMTOKEN\"\/>\n<\/xs:schema>","inputXml":"<value>12-blue<\/value>","inlineResources":{}}
const otherXml = "<value>12 blue<\/value>"
</script>

# xs:NMTOKEN

Accept a token made from XML name characters.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:NMTOKEN` when a single token may contain name characters such as digits and punctuation. A digit can appear first. The lexical rule permits colons without resolving them as namespaces.

## Try it

A digit-leading token passes. A value split by a space fails.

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

W3C XSD 1.1 Datatypes · [3.4.4 NMTOKEN](/reference/standards/xsd-1.1/datatypes#NMTOKEN)
