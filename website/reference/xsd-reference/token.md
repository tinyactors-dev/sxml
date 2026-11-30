---
title: "xs:token"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"label\"><xs:simpleType>\n    <xs:restriction base=\"xs:token\"><xs:enumeration value=\"Tea Shop\"\/><\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<label>  Tea&#x9;   Shop  <\/label>","inlineResources":{}}
const otherXml = "<label>Tea Store<\/label>"
</script>

# xs:token

Trim and collapse whitespace in a text value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:token` when labels should compare equal despite differences in padding or runs of whitespace. The resulting value can still contain single spaces.

## Try it

The first label collapses to the enumeration value. The second changes the actual word.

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

W3C XSD 1.1 Datatypes · [3.4.2 token](/reference/standards/xsd-1.1/datatypes#token)
