---
title: "xs:maxExclusive"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:date\">\n      <xs:maxExclusive value=\"2027-01-01\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>2026-12-31<\/value>","inlineResources":{}}
const otherXml = "<value>2027-01-01<\/value>"
</script>

# xs:maxExclusive

Set an upper bound that excludes the boundary value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:maxExclusive` to end a half-open interval or require a value to be strictly below a threshold.

## Try it

December 31 precedes the cutoff. January 1 is the cutoff itself and fails.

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

W3C XSD 1.1 Datatypes · [4.3.8 maxExclusive](/reference/standards/xsd-1.1/datatypes#element-maxExclusive)
