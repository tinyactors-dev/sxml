---
title: "xs:extension in xs:complexContent"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:complexType name=\"Item\"><xs:sequence>\n    <xs:element name=\"code\" type=\"xs:string\"\/>\n  <\/xs:sequence><\/xs:complexType>\n  <xs:complexType name=\"PricedItem\"><xs:complexContent>\n    <xs:extension base=\"Item\"><xs:sequence>\n      <xs:element name=\"price\" type=\"xs:decimal\"\/>\n    <\/xs:sequence><\/xs:extension>\n  <\/xs:complexContent><\/xs:complexType>\n  <xs:element name=\"item\" type=\"PricedItem\"\/>\n<\/xs:schema>","inputXml":"<item><code>A1<\/code><price>4.50<\/price><\/item>","inlineResources":{}}
const otherXml = "<item><price>4.50<\/price><code>A1<\/code><\/item>"
</script>

# xs:extension in xs:complexContent

Derive a complex type by adding children or attributes.

[XSD reference](/reference/xsd-reference/)

## When to use it

Extend a complex type to preserve its existing content while adding fields. With sequences, the extension's child model follows the base model.

## Try it

The extended item puts a price after its inherited code. Swap the children to see why order matters.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, openContent?, ((group | all | choice | sequence)?, ((attribute | attributeGroup)*, anyAttribute?), assert*))
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `base` | `QName` | — |
| `id` | `ID` | — |

W3C XSD 1.1 Structures · [3.4 Complex Type Definitions](/reference/standards/xsd-1.1/structures#element-complexContent..extension)
