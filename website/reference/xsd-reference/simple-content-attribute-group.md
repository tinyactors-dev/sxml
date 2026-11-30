---
title: "xs:attributeGroup in xs:simpleContent"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:attributeGroup name=\"Units\">\n    <xs:attribute name=\"unit\" type=\"xs:string\" use=\"required\"\/>\n  <\/xs:attributeGroup>\n  <xs:element name=\"weight\"><xs:complexType><xs:simpleContent>\n    <xs:extension base=\"xs:decimal\"><xs:attributeGroup ref=\"Units\"\/><\/xs:extension>\n  <\/xs:simpleContent><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<weight unit=\"kg\">12<\/weight>","inlineResources":{}}
const otherXml = "<weight>12<\/weight>"
</script>

# xs:attributeGroup in xs:simpleContent

Apply a group of attributes to an element with typed text.

[XSD reference](/reference/xsd-reference/)

## When to use it

Reference a named attribute group inside the extension or restriction of simple content. This keeps attributes such as units consistent across several text-valued elements.

## Try it

The group supplies the required unit. The other preset leaves out that attribute.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `ref` | `QName` | — |

W3C XSD 1.1 Structures · [3.4 Complex Type Definitions](/reference/standards/xsd-1.1/structures#element-simpleContent..attributeGroup)
