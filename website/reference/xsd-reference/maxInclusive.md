---
title: "xs:maxInclusive"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:decimal\">\n      <xs:maxInclusive value=\"5.00\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>5.00<\/value>","inlineResources":{}}
const otherXml = "<value>5.01<\/value>"
</script>

# xs:maxInclusive

Set an upper bound that includes the boundary value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:maxInclusive` for a deadline, cap, or other upper bound when equality is allowed. The comparison uses the base type's ordering.

## Try it

The maximum rate is exactly 5.00. A slightly higher value fails.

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

W3C XSD 1.1 Datatypes · [4.3.7 maxInclusive](/reference/standards/xsd-1.1/datatypes#element-maxInclusive)
