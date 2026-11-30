---
title: "xs:key"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"items\"><xs:complexType><xs:sequence>\n    <xs:element name=\"item\" maxOccurs=\"unbounded\"><xs:complexType>\n      <xs:attribute name=\"id\" type=\"xs:string\"\/>\n    <\/xs:complexType><\/xs:element>\n  <\/xs:sequence><\/xs:complexType>\n    <xs:key name=\"itemIds\"><xs:selector xpath=\"item\"\/><xs:field xpath=\"@id\"\/><\/xs:key>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<items><item id=\"a\"\/><item id=\"b\"\/><\/items>","inlineResources":{}}
const otherXml = "<items><item id=\"a\"\/><item\/><\/items>"
</script>

# xs:key

Require a complete, unique key in every selected row.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:key` for a local table of identities. Every selected row needs a value for each field, and the combined field values must be unique.

## Try it

The schema makes the attribute optional at the element level. The key still fails when a selected row leaves it out.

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

W3C XSD 1.1 Structures · [3.11 Identity-constraint Definitions](/reference/standards/xsd-1.1/structures#element-key)
