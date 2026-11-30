---
title: "xs:minLength"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:token\">\n      <xs:minLength value=\"2\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>  Ada  <\/value>","inlineResources":{}}
const otherXml = "<value>  A  <\/value>"
</script>

# xs:minLength

Require a value to meet a minimum length.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:minLength` to exclude empty or too-short values. Choose a base type with the whitespace behavior you want before measuring length.

## Try it

The token type collapses surrounding whitespace. A name padded with spaces still needs at least two characters.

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

W3C XSD 1.1 Datatypes · [4.3.2 minLength](/reference/standards/xsd-1.1/datatypes#element-minLength)
