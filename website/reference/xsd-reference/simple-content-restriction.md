---
title: "xs:restriction in xs:simpleContent"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:complexType name=\"Measurement\"><xs:simpleContent>\n    <xs:extension base=\"xs:integer\">\n      <xs:attribute name=\"unit\" type=\"xs:string\"\/>\n    <\/xs:extension>\n  <\/xs:simpleContent><\/xs:complexType>\n  <xs:complexType name=\"Count\"><xs:simpleContent>\n    <xs:restriction base=\"Measurement\">\n      <xs:minInclusive value=\"0\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleContent><\/xs:complexType>\n  <xs:element name=\"count\" type=\"Count\"\/>\n<\/xs:schema>","inputXml":"<count unit=\"items\">3<\/count>","inlineResources":{}}
const otherXml = "<count unit=\"items\">-1<\/count>"
</script>

# xs:restriction in xs:simpleContent

Narrow the text or attributes of a type with simple content.

[XSD reference](/reference/xsd-reference/)

## When to use it

Restrict a complex type with simple content when a derived element needs stricter rules for its text or attributes. Facets apply to its simple value.

## Try it

The base allows any integer measurement. The derived type accepts only zero or greater.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (simpleType?, (minExclusive | minInclusive | maxExclusive | maxInclusive | totalDigits | fractionDigits | length | minLength | maxLength | enumeration | whiteSpace | pattern | assertion | {any with namespace: ##other})*)?, ((attribute | attributeGroup)*, anyAttribute?), assert*)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `base` | `QName` | — |
| `id` | `ID` | — |

W3C XSD 1.1 Structures · [3.4 Complex Type Definitions](/reference/standards/xsd-1.1/structures#element-simpleContent..restriction)
