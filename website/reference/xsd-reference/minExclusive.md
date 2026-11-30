---
title: "xs:minExclusive"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:decimal\">\n      <xs:minExclusive value=\"0\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>0.01<\/value>","inlineResources":{}}
const otherXml = "<value>0<\/value>"
</script>

# xs:minExclusive

Set a lower bound that excludes the boundary value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:minExclusive` when a quantity must be strictly greater than a threshold. A decimal amount can be positive without being a whole number.

## Try it

The amount must be positive. The smallest displayed amount passes and zero fails.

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

W3C XSD 1.1 Datatypes · [4.3.9 minExclusive](/reference/standards/xsd-1.1/datatypes#element-minExclusive)
