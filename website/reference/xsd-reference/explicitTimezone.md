---
title: "xs:explicitTimezone"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:date\">\n      <xs:explicitTimezone value=\"required\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>2026-11-30Z<\/value>","inlineResources":{}}
const otherXml = "<value>2026-11-30<\/value>"
</script>

# xs:explicitTimezone

Require or forbid an explicit timezone in a temporal value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:explicitTimezone` on a temporal type to choose `required`, `prohibited`, or `optional`, subject to the base type's restriction. `xs:dateTimeStamp` is a built-in type with a required timezone.

## Try it

The date must record a timezone. The date with `Z` passes and the plain date fails.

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
| `value` | `NCName` | — |

W3C XSD 1.1 Datatypes · [4.3.14 explicitTimezone](/reference/standards/xsd-1.1/datatypes#element-explicitTimezone)
