---
title: "xs:restriction in xs:complexContent"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:complexType name=\"Items\"><xs:sequence>\n    <xs:element name=\"item\" type=\"xs:string\" maxOccurs=\"unbounded\"\/>\n  <\/xs:sequence><\/xs:complexType>\n  <xs:complexType name=\"SingleItem\"><xs:complexContent>\n    <xs:restriction base=\"Items\"><xs:sequence>\n      <xs:element name=\"item\" type=\"xs:string\" maxOccurs=\"1\"\/>\n    <\/xs:sequence><\/xs:restriction>\n  <\/xs:complexContent><\/xs:complexType>\n  <xs:element name=\"order\" type=\"SingleItem\"\/>\n<\/xs:schema>","inputXml":"<order><item>Tea<\/item><\/order>","inlineResources":{}}
const otherXml = "<order><item>Tea<\/item><item>Cake<\/item><\/order>"
</script>

# xs:restriction in xs:complexContent

Derive a complex type with a narrower content model.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use complex-content restriction when every instance of the derived type must still fit the base model. A derived type can lower an occurrence limit or require content that was optional.

## Try it

The base type permits arbitrarily many items. The derived type permits only one.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, openContent?, (group | all | choice | sequence)?, ((attribute | attributeGroup)*, anyAttribute?), assert*)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `base` | `QName` | — |
| `id` | `ID` | — |

W3C XSD 1.1 Structures · [3.4 Complex Type Definitions](/reference/standards/xsd-1.1/structures#element-complexContent..restriction)
