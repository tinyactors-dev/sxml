---
title: "xs:openContent"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"order\"><xs:complexType>\n    <xs:openContent mode=\"suffix\"><xs:any namespace=\"##other\" processContents=\"skip\"\/><\/xs:openContent>\n    <xs:sequence><xs:element name=\"item\" type=\"xs:string\"\/><\/xs:sequence>\n  <\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<order xmlns:e=\"urn:extra\"><item>Tea<\/item><e:note\/><\/order>","inlineResources":{}}
const otherXml = "<order xmlns:e=\"urn:extra\"><e:note\/><item>Tea<\/item><\/order>"
</script>

# xs:openContent

Allow extension elements in an individual complex type.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:openContent` to allow a wildcard alongside a type's named children. Choose `interleave` to allow the wildcard children throughout the model or `suffix` to allow them after its named content.

## Try it

The foreign element can follow the item. Move it before the required item, then change `suffix` to `interleave` and try again.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, any?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `mode` | `(none \| interleave \| suffix)` | `interleave` |

W3C XSD 1.1 Structures · [3.4 Complex Type Definitions](/reference/standards/xsd-1.1/structures#element-openContent)
