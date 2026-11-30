---
title: "xs:complexType"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:complexType name=\"Address\"><xs:sequence>\n    <xs:element name=\"city\" type=\"xs:string\"\/>\n  <\/xs:sequence><\/xs:complexType>\n  <xs:element name=\"shipTo\" type=\"Address\"\/>\n  <xs:element name=\"billTo\" type=\"Address\"\/>\n<\/xs:schema>","inputXml":"<shipTo><city>Tallinn<\/city><\/shipTo>","inlineResources":{}}
const otherXml = "<billTo\/>"
</script>

# xs:complexType

Describe an element that can contain children or attributes.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use a named `xs:complexType` when several elements share a shape. Put the content model first, followed by attributes and any assertions.

## Try it

Both roots share the same type. Run the `shipTo` preset, then switch to `billTo` with its required child missing.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (simpleContent | complexContent | (openContent?, (group | all | choice | sequence)?, ((attribute | attributeGroup)*, anyAttribute?), assert*)))
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `abstract` | `boolean` | `false` |
| `block` | `(#all \| List of (extension \| restriction))` | — |
| `final` | `(#all \| List of (extension \| restriction))` | — |
| `id` | `ID` | — |
| `mixed` | `boolean` | — |
| `name` | `NCName` | — |
| `defaultAttributesApply` | `boolean` | `true` |

W3C XSD 1.1 Structures · [3.4 Complex Type Definitions](/reference/standards/xsd-1.1/structures#element-complexType)
