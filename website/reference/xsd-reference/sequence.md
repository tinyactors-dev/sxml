---
title: "xs:sequence"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"order\">\n    <xs:complexType>\n      <xs:sequence>\n        <xs:element name=\"item\" type=\"xs:string\"\/>\n        <xs:element name=\"quantity\" type=\"xs:positiveInteger\"\/>\n      <\/xs:sequence>\n    <\/xs:complexType>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<order>\n  <item>Tea<\/item>\n  <quantity>2<\/quantity>\n<\/order>","inlineResources":{}}
const otherXml = "<order>\n  <quantity>2<\/quantity>\n  <item>Tea<\/item>\n<\/order>"
</script>

# xs:sequence

Require child elements to appear in a given order.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:sequence` in a complex type to describe a list of children in order. Each member occurs once by default. Set `minOccurs="0"` to make a member optional or `maxOccurs` to allow repeats.

## Try it

The schema expects an item followed by a quantity. The invalid preset swaps them. Delete the quantity to see a different error.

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

W3C XSD 1.1 Structures · [3.8 Model Groups](/reference/standards/xsd-1.1/structures#element-sequence)
