---
title: "xs:minInclusive"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:integer\">\n      <xs:minInclusive value=\"0\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>0<\/value>","inlineResources":{}}
const otherXml = "<value>-1<\/value>"
</script>

# xs:minInclusive

Set a lower bound that includes the boundary value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:minInclusive` when the lower boundary is itself a valid value, such as zero for an inventory count.

## Try it

Zero fits the type. A negative count fails.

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
| `value` | `anySimpleType` | — |

W3C XSD 1.1 Datatypes · [4.3.10 minInclusive](/reference/standards/xsd-1.1/datatypes#element-minInclusive)
