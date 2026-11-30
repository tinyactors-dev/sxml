---
title: "xs:maxLength"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:hexBinary\">\n      <xs:maxLength value=\"2\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>0AFF<\/value>","inlineResources":{}}
const otherXml = "<value>0AFF01<\/value>"
</script>

# xs:maxLength

Set the largest permitted length.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:maxLength` to cap the length of text, decoded binary data, or a typed list. Combine it with a lower bound when the domain has both.

## Try it

Two decoded bytes fit. The failing sample has three decoded bytes.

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

W3C XSD 1.1 Datatypes · [4.3.3 maxLength](/reference/standards/xsd-1.1/datatypes#element-maxLength)
