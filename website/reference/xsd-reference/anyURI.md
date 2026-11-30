---
title: "xs:anyURI"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"link\" type=\"xs:anyURI\"\/>\n<\/xs:schema>","inputXml":"<link>..\/images\/chart.svg<\/link>","inlineResources":{}}
const otherXml = "<link>https:\/\/example.org\/report<\/link>"
</script>

# xs:anyURI

Carry a URI reference, including a relative reference.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:anyURI` for links and identifiers. XSD 1.1 gives it a broad lexical space. Validation does not resolve a link, check that it exists, or require a specific scheme.

## Try it

Both presets pass. Compare a relative reference with an absolute one.

<BookExercise :config="example" :alternate-xml="otherXml" alternate-is-valid expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`length`](/reference/xsd-reference/length), [`minLength`](/reference/xsd-reference/minLength), [`maxLength`](/reference/xsd-reference/maxLength), [`pattern`](/reference/xsd-reference/pattern), [`enumeration`](/reference/xsd-reference/enumeration), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | false |
| bounded | false |
| cardinality | countably infinite |
| numeric | false |

W3C XSD 1.1 Datatypes · [3.3.17 anyURI](/reference/standards/xsd-1.1/datatypes#anyURI)
