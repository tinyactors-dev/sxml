---
title: "xs:extension in xs:simpleContent"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"weight\"><xs:complexType><xs:simpleContent>\n    <xs:extension base=\"xs:decimal\">\n      <xs:attribute name=\"unit\" type=\"xs:string\" use=\"required\"\/>\n    <\/xs:extension>\n  <\/xs:simpleContent><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<weight unit=\"kg\">5.25<\/weight>","inlineResources":{}}
const otherXml = "<weight unit=\"kg\">heavy<\/weight>"
</script>

# xs:extension in xs:simpleContent

Keep a text datatype and add attributes.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use this extension when a value needs metadata such as a unit. The element text still follows the base type.

## Try it

The schema extends `xs:decimal` with a required unit. The invalid quantity uses the right unit and a non-decimal value.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, ((attribute | attributeGroup)*, anyAttribute?), assert*)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `base` | `QName` | — |
| `id` | `ID` | — |

W3C XSD 1.1 Structures · [3.4 Complex Type Definitions](/reference/standards/xsd-1.1/structures#element-simpleContent..extension)
