---
title: "xs:keyref"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"catalog\"><xs:complexType><xs:sequence>\n    <xs:element name=\"item\"><xs:complexType><xs:attribute name=\"id\" type=\"xs:string\"\/><\/xs:complexType><\/xs:element>\n    <xs:element name=\"use\"><xs:complexType><xs:attribute name=\"target\" type=\"xs:string\"\/><\/xs:complexType><\/xs:element>\n  <\/xs:sequence><\/xs:complexType>\n    <xs:key name=\"itemIds\"><xs:selector xpath=\"item\"\/><xs:field xpath=\"@id\"\/><\/xs:key>\n    <xs:keyref name=\"targets\" refer=\"itemIds\"><xs:selector xpath=\"use\"\/><xs:field xpath=\"@target\"\/><\/xs:keyref>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<catalog><item id=\"a\"\/><use target=\"a\"\/><\/catalog>","inlineResources":{}}
const otherXml = "<catalog><item id=\"a\"\/><use target=\"b\"\/><\/catalog>"
</script>

# xs:keyref

Require selected field values to match an existing key.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:keyref` for a relationship between rows. Its `refer` points to an `xs:key` or `xs:unique` with the same number of fields.

## Try it

The passing use points to the item with ID `a`. The invalid use points to an absent ID.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (selector, field+)?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `name` | `NCName` | — |
| `ref` | `QName` | — |
| `refer` | `QName` | — |

W3C XSD 1.1 Structures · [3.11 Identity-constraint Definitions](/reference/standards/xsd-1.1/structures#element-keyref)
