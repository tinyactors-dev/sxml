---
title: "xs:pattern"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:string\">\n      <xs:pattern value=\"[A-Z]{2}[0-9]{3}\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>AB123<\/value>","inlineResources":{}}
const otherXml = "<value>Ab123<\/value>"
</script>

# xs:pattern

Restrict the spelling of a value with an XSD regular expression.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:pattern` for structured codes. XSD regexes match the full lexical value, so write the required prefix, characters, and repetitions directly.

## Try it

The sample requires two uppercase ASCII letters and three digits. Lowercase letters fail.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `value` | `string` | — |

W3C XSD 1.1 Datatypes · [4.3.4 pattern](/reference/standards/xsd-1.1/datatypes#element-pattern)
