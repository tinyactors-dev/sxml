---
title: "xs:whiteSpace"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"label\"><xs:simpleType><xs:restriction base=\"xs:string\">\n    <xs:whiteSpace value=\"collapse\"\/>\n    <xs:enumeration value=\"Tea Shop\"\/>\n  <\/xs:restriction><\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<label>  Tea   Shop  <\/label>","inlineResources":{}}
const otherXml = "<label>  Tea   Store  <\/label>"
</script>

# xs:whiteSpace

Choose how a type normalizes whitespace before validation.

[XSD reference](/reference/xsd-reference/)

## When to use it

`preserve` keeps whitespace, `replace` turns tabs and line breaks into spaces, and `collapse` also trims and compresses runs of spaces. A base type can fix or constrain this setting.

## Try it

Collapse turns the first input into the enumerated value. Edit the schema to use `preserve` and rerun it.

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
| `value` | `(collapse \| preserve \| replace)` | — |

W3C XSD 1.1 Datatypes · [4.3.6 whiteSpace](/reference/standards/xsd-1.1/datatypes#element-whiteSpace)
