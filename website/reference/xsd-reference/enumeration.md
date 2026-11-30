---
title: "xs:enumeration"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:integer\">\n      <xs:enumeration value=\"7\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>007<\/value>","inlineResources":{}}
const otherXml = "<value>008<\/value>"
</script>

# xs:enumeration

Restrict a type to explicitly listed values.

[XSD reference](/reference/xsd-reference/)

## When to use it

Write one `xs:enumeration` per allowed value. The base type determines equality, so several different spellings can represent the same enumerated value.

## Try it

The type lists the integer 7. The spelling `007` represents the same value. The failing preset represents 8.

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
| `value` | `anySimpleType` | — |

W3C XSD 1.1 Datatypes · [4.3.5 enumeration](/reference/standards/xsd-1.1/datatypes#element-enumeration)
