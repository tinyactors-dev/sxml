---
title: "xs:attribute"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"item\"><xs:complexType>\n    <xs:attribute name=\"code\" type=\"xs:integer\" use=\"required\"\/>\n  <\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<item code=\"7\"\/>","inlineResources":{}}
const otherXml = "<item\/>"
</script>

# xs:attribute

Declare an attribute and constrain its value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Declare a local attribute inside a complex type. Set `use="required"` when the attribute must be present, or declare it globally and refer to it with `ref`.

## Try it

The passing input supplies the required code. Delete it or give it a non-integer value.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, simpleType?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `default` | `string` | — |
| `fixed` | `string` | — |
| `form` | `(qualified \| unqualified)` | — |
| `id` | `ID` | — |
| `name` | `NCName` | — |
| `ref` | `QName` | — |
| `targetNamespace` | `anyURI` | — |
| `type` | `QName` | — |
| `use` | `(optional \| prohibited \| required)` | `optional` |
| `inheritable` | `boolean` | — |

W3C XSD 1.1 Structures · [3.2 Attribute Declarations](/reference/standards/xsd-1.1/structures#element-attribute)
