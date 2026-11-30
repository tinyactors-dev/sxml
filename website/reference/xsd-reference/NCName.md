---
title: "xs:NCName"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:NCName\"\/>\n<\/xs:schema>","inputXml":"<value>item-code<\/value>","inlineResources":{}}
const otherXml = "<value>catalog:item<\/value>"
</script>

# xs:NCName

Check the shape of a name without a colon.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:NCName` for local names or namespace prefixes stored as values. Its name-character rules allow hyphens after the first character.

## Try it

Compare a local name with text that includes a namespace prefix and colon.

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

W3C XSD 1.1 Datatypes · [3.4.7 NCName](/reference/standards/xsd-1.1/datatypes#NCName)
