---
title: "xs:element"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"price\" type=\"xs:decimal\"\/>\n<\/xs:schema>","inputXml":"<price>19.95<\/price>","inlineResources":{}}
const otherXml = "<cost>19.95<\/cost>"
</script>

# xs:element

Declare an XML element and give it a type.

[XSD reference](/reference/xsd-reference/)

## When to use it

Put a declaration directly inside `xs:schema` to make the element available as a document root. Declare an element locally inside a content model to describe a child. Use `type` for a named type or write an inline `xs:simpleType` or `xs:complexType`.

## Try it

Run the sample, then load the invalid XML. The error identifies the undeclared root element by name.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, ((simpleType | complexType)?, alternative*, (unique | key | keyref)*))
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `abstract` | `boolean` | `false` |
| `block` | `(#all \| List of (extension \| restriction \| substitution))` | — |
| `default` | `string` | — |
| `final` | `(#all \| List of (extension \| restriction))` | — |
| `fixed` | `string` | — |
| `form` | `(qualified \| unqualified)` | — |
| `id` | `ID` | — |
| `maxOccurs` | `(nonNegativeInteger \| unbounded)` | `1` |
| `minOccurs` | `nonNegativeInteger` | `1` |
| `name` | `NCName` | — |
| `nillable` | `boolean` | `false` |
| `ref` | `QName` | — |
| `substitutionGroup` | `List of QName` | — |
| `targetNamespace` | `anyURI` | — |
| `type` | `QName` | — |

W3C XSD 1.1 Structures · [3.3 Element Declarations](/reference/standards/xsd-1.1/structures#element-element)
