---
title: "xs:union"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:simpleType name=\"Unknown\"><xs:restriction base=\"xs:string\">\n    <xs:enumeration value=\"unknown\"\/>\n  <\/xs:restriction><\/xs:simpleType>\n  <xs:element name=\"estimate\"><xs:simpleType>\n    <xs:union memberTypes=\"xs:decimal Unknown\"\/>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<estimate>12.5<\/estimate>","inlineResources":{}}
const otherXml = "<estimate>unsure<\/estimate>"
</script>

# xs:union

Allow a value that matches any of several datatypes.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:union` when a field can take several distinct kinds of simple value. Supply named `memberTypes`, inline simple types, or both.

## Try it

The first sample is a number. Try `unknown` or the failing third spelling.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, simpleType*)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `memberTypes` | `List of QName` | — |

W3C XSD 1.1 Structures · [3.16 Simple Type Definitions](/reference/standards/xsd-1.1/structures#element-union)
