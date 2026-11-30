---
title: "xs:NMTOKENS"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:NMTOKENS\"\/>\n<\/xs:schema>","inputXml":"<value>blue 12-red<\/value>","inlineResources":{}}
const otherXml = "<value> <\/value>"
</script>

# xs:NMTOKENS

Accept a nonempty whitespace-separated list of name tokens.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:NMTOKENS` for compact lists of XML name tokens. Each item follows the rules of `xs:NMTOKEN`.

## Try it

The first sample is a list of two tokens. The failing sample contains an empty list.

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

W3C XSD 1.1 Datatypes · [3.4.5 NMTOKENS](/reference/standards/xsd-1.1/datatypes#NMTOKENS)
