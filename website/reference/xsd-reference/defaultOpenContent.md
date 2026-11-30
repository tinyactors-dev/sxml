---
title: "xs:defaultOpenContent"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:defaultOpenContent mode=\"suffix\">\n    <xs:any namespace=\"urn:extras\" processContents=\"skip\"\/>\n  <\/xs:defaultOpenContent>\n  <xs:element name=\"order\"><xs:complexType><xs:sequence>\n    <xs:element name=\"item\" type=\"xs:string\"\/>\n  <\/xs:sequence><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<order xmlns:e=\"urn:extras\"><item>Tea<\/item><e:gift\/><\/order>","inlineResources":{}}
const otherXml = "<order xmlns:e=\"urn:extras\"><e:gift\/><item>Tea<\/item><\/order>"
</script>

# xs:defaultOpenContent

Set a wildcard policy for eligible complex types in a schema.

[XSD reference](/reference/xsd-reference/)

## When to use it

Declare `xs:defaultOpenContent` once near the top of the schema. It supplies open content to eligible types without their own declaration, with `appliesToEmpty` controlling types that have empty content.

## Try it

The foreign element follows an order's required item. The invalid preset puts it before the item, where the suffix wildcard cannot match it.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, any)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `appliesToEmpty` | `boolean` | `false` |
| `id` | `ID` | — |
| `mode` | `(interleave \| suffix)` | `interleave` |

W3C XSD 1.1 Structures · [3.17 Schemas as a Whole](/reference/standards/xsd-1.1/structures#element-defaultOpenContent)
