---
title: "xs:group"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:group name=\"PersonName\"><xs:sequence>\n    <xs:element name=\"given\" type=\"xs:string\"\/>\n    <xs:element name=\"family\" type=\"xs:string\"\/>\n  <\/xs:sequence><\/xs:group>\n  <xs:element name=\"buyer\"><xs:complexType><xs:group ref=\"PersonName\"\/><\/xs:complexType><\/xs:element>\n  <xs:element name=\"seller\"><xs:complexType><xs:group ref=\"PersonName\"\/><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<buyer><given>Ada<\/given><family>Lovelace<\/family><\/buyer>","inlineResources":{}}
const otherXml = "<seller><given>Ada<\/given><\/seller>"
</script>

# xs:group

Name a content model and reuse it in several places.

[XSD reference](/reference/xsd-reference/)

## When to use it

Declare an `xs:group` at the top level around a compositor such as `xs:sequence`. Refer to it in a content model with `ref`.

## Try it

Two roots reuse the same name fields. The failing input omits the second field.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (all | choice | sequence)?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `maxOccurs` | `(nonNegativeInteger \| unbounded)` | `1` |
| `minOccurs` | `nonNegativeInteger` | `1` |
| `name` | `NCName` | — |
| `ref` | `QName` | — |

W3C XSD 1.1 Structures · [3.7 Model Group Definitions](/reference/standards/xsd-1.1/structures#element-group)
