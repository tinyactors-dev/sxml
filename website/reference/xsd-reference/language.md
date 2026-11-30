---
title: "xs:language"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:language\"\/>\n<\/xs:schema>","inputXml":"<value>en-GB<\/value>","inlineResources":{}}
const otherXml = "<value>en_GB<\/value>"
</script>

# xs:language

Check the shape of a language tag.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:language` for language identifiers such as `en-GB`. The lexical rule checks the tag's shape. A language registry is a separate source of which subtags are assigned.

## Try it

Try a hyphen between the language and region, then check an underscore.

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

W3C XSD 1.1 Datatypes · [3.4.3 language](/reference/standards/xsd-1.1/datatypes#language)
