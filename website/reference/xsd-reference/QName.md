---
title: "xs:QName"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:QName\"\/>\n<\/xs:schema>","inputXml":"<value>xml:lang<\/value>","inlineResources":{}}
const otherXml = "<value>unbound:lang<\/value>"
</script>

# xs:QName

Resolve a qualified name using the XML namespace context.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:QName` for references to named XML resources. Validation resolves a prefix to its namespace, so different prefixes can name the same value.

## Try it

The predefined `xml` prefix is bound. The failing preset uses a prefix with no namespace declaration.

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

W3C XSD 1.1 Datatypes · [3.3.18 QName](/reference/standards/xsd-1.1/datatypes#QName)
