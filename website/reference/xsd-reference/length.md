---
title: "xs:length"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:string\">\n      <xs:length value=\"3\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>A10<\/value>","inlineResources":{}}
const otherXml = "<value>A1<\/value>"
</script>

# xs:length

Require a value to have exactly the specified length.

[XSD reference](/reference/xsd-reference/)

## When to use it

For strings, `xs:length` counts characters. For binary types it counts decoded bytes, and for list types it counts items.

## Try it

The code must have three characters. The failing code has two.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `fixed` | `boolean` | `false` |
| `id` | `ID` | — |
| `value` | `nonNegativeInteger` | — |

W3C XSD 1.1 Datatypes · [4.3.1 length](/reference/standards/xsd-1.1/datatypes#element-length)
