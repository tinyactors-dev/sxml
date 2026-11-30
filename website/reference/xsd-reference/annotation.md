---
title: "xs:annotation"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"name\" type=\"xs:string\">\n    <xs:annotation><xs:documentation>Display name<\/xs:documentation><\/xs:annotation>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<name>Ada<\/name>","inlineResources":{}}
const otherXml = "<name>Grace<\/name>"
</script>

# xs:annotation

Attach human-readable or machine-readable metadata to a schema.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:annotation` on a declaration or at the schema top level. It can group `xs:documentation` for people and `xs:appinfo` for other tools.

## Try it

Both presets validate. Edit the annotation and run again to see that the string type still governs the instance.

<BookExercise :config="example" :alternate-xml="otherXml" alternate-is-valid expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(appinfo | documentation)*
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |

W3C XSD 1.1 Structures · [3.15 Annotations](/reference/standards/xsd-1.1/structures#element-annotation)
