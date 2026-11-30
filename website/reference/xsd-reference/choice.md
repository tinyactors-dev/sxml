---
title: "xs:choice"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"contact\"><xs:complexType><xs:choice>\n    <xs:element name=\"email\" type=\"xs:string\"\/>\n    <xs:element name=\"phone\" type=\"xs:string\"\/>\n  <\/xs:choice><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<contact><email>team@example.org<\/email><\/contact>","inlineResources":{}}
const otherXml = "<contact><email>team@example.org<\/email><phone>5550100<\/phone><\/contact>"
</script>

# xs:choice

Select one branch of a content model at each occurrence.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:choice` when one of several child patterns is allowed. Each branch can be a single element or a group of elements.

## Try it

A contact can contain an email address or a phone number. The invalid preset supplies both.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (element | group | choice | sequence | any)*)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `maxOccurs` | `(nonNegativeInteger \| unbounded)` | `1` |
| `minOccurs` | `nonNegativeInteger` | `1` |

W3C XSD 1.1 Structures · [3.8 Model Groups](/reference/standards/xsd-1.1/structures#element-choice)
