---
title: "xs:Name"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:Name\"\/>\n<\/xs:schema>","inputXml":"<value>catalog:item<\/value>","inlineResources":{}}
const otherXml = "<value>9item<\/value>"
</script>

# xs:Name

Check that text has the shape of an XML Name.

[XSD reference](/reference/xsd-reference/)

## When to use it

`xs:Name` follows the XML production for names, including the first-character rule and permission to use colons. Use `xs:QName` to resolve a namespace prefix.

## Try it

A colon can appear in an XML Name. A digit at the start fails.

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

W3C XSD 1.1 Datatypes · [3.4.6 Name](/reference/standards/xsd-1.1/datatypes#Name)
