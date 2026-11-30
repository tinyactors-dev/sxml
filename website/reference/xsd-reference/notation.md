---
title: "xs:notation"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:notation name=\"svg\" public=\"image\/svg+xml\"\/>\n  <xs:simpleType name=\"Format\"><xs:restriction base=\"xs:NOTATION\">\n    <xs:enumeration value=\"svg\"\/>\n  <\/xs:restriction><\/xs:simpleType>\n  <xs:element name=\"format\" type=\"Format\"\/>\n<\/xs:schema>","inputXml":"<format>svg<\/format>","inlineResources":{}}
const otherXml = "<format>bitmap<\/format>"
</script>

# xs:notation

Declare a symbolic name for a notation or format.

[XSD reference](/reference/xsd-reference/)

## When to use it

Declare `xs:notation` at the top level with a public identifier, a system identifier, or both. Use the name in an enumeration derived from `xs:NOTATION` when an instance must select a declared notation.

## Try it

The declaration supplies the name used by the restricted type. Try a different name.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `name` | `NCName` | — |
| `public` | `token` | — |
| `system` | `anyURI` | — |

W3C XSD 1.1 Structures · [3.14 Notation Declarations](/reference/standards/xsd-1.1/structures#element-notation)
