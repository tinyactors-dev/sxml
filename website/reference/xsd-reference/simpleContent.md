---
title: "xs:simpleContent"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"price\"><xs:complexType><xs:simpleContent>\n    <xs:extension base=\"xs:decimal\">\n      <xs:attribute name=\"currency\" type=\"xs:string\" use=\"required\"\/>\n    <\/xs:extension>\n  <\/xs:simpleContent><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<price currency=\"EUR\">12.50<\/price>","inlineResources":{}}
const otherXml = "<price currency=\"EUR\"><amount>12.50<\/amount><\/price>"
</script>

# xs:simpleContent

Use a simple text value together with attributes.

[XSD reference](/reference/xsd-reference/)

## When to use it

Wrap an extension or restriction in `xs:simpleContent` when an element carries typed text and attributes. A price can have decimal text and a currency attribute.

## Try it

Enter a decimal amount and a currency. The invalid preset adds a child to the price.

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

W3C XSD 1.1 Structures · [3.4 Complex Type Definitions](/reference/standards/xsd-1.1/structures#element-simpleContent)
