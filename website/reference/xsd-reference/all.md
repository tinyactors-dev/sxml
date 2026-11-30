---
title: "xs:all"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"address\"><xs:complexType><xs:all>\n    <xs:element name=\"city\" type=\"xs:string\"\/>\n    <xs:element name=\"postalCode\" type=\"xs:string\"\/>\n  <\/xs:all><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<address><postalCode>10111<\/postalCode><city>Tallinn<\/city><\/address>","inlineResources":{}}
const otherXml = "<address><city>Tallinn<\/city><postalCode>10111<\/postalCode><city>Tartu<\/city><\/address>"
</script>

# xs:all

Allow the declared children in any order.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:all` when each child has its own occurrence limit and order does not carry meaning. The default for each child is one occurrence.

## Try it

The sample reverses the order of the declarations and still passes. The failing preset repeats the city.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (element | any | group)*)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `maxOccurs` | `(0 \| 1)` | `1` |
| `minOccurs` | `(0 \| 1)` | `1` |

W3C XSD 1.1 Structures · [3.8 Model Groups](/reference/standards/xsd-1.1/structures#element-all)
