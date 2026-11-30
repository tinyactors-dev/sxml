---
title: "xs:complexContent"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:complexType name=\"Record\"><xs:sequence>\n    <xs:element name=\"id\" type=\"xs:string\"\/>\n  <\/xs:sequence><\/xs:complexType>\n  <xs:complexType name=\"NamedRecord\"><xs:complexContent>\n    <xs:extension base=\"Record\"><xs:sequence>\n      <xs:element name=\"name\" type=\"xs:string\"\/>\n    <\/xs:sequence><\/xs:extension>\n  <\/xs:complexContent><\/xs:complexType>\n  <xs:element name=\"record\" type=\"NamedRecord\"\/>\n<\/xs:schema>","inputXml":"<record><id>a<\/id><name>Ada<\/name><\/record>","inlineResources":{}}
const otherXml = "<record><name>Ada<\/name><\/record>"
</script>

# xs:complexContent

Derive a type for an element that can contain other elements.

[XSD reference](/reference/xsd-reference/)

## When to use it

Put an extension or restriction inside `xs:complexContent` to derive one complex type from another. Derivation preserves a relationship between the named types.

## Try it

The extended record adds a child after the base record's child. The invalid sample leaves out the inherited child.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (restriction | extension))
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `mixed` | `boolean` | — |

W3C XSD 1.1 Structures · [3.4 Complex Type Definitions](/reference/standards/xsd-1.1/structures#element-complexContent)
