---
title: "xs:attributeGroup"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:attributeGroup name=\"Versioned\">\n    <xs:attribute name=\"revision\" type=\"xs:positiveInteger\" use=\"required\"\/>\n  <\/xs:attributeGroup>\n  <xs:element name=\"draft\"><xs:complexType><xs:attributeGroup ref=\"Versioned\"\/><\/xs:complexType><\/xs:element>\n  <xs:element name=\"release\"><xs:complexType><xs:attributeGroup ref=\"Versioned\"\/><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<draft revision=\"1\"\/>","inlineResources":{}}
const otherXml = "<release revision=\"0\"\/>"
</script>

# xs:attributeGroup

Reuse a named set of attribute declarations.

[XSD reference](/reference/xsd-reference/)

## When to use it

Declare an `xs:attributeGroup` at the schema top level. Reference it with `ref` from each type that shares those attributes.

## Try it

Either root uses the same revision group. The failing document uses revision zero.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, ((attribute | attributeGroup)*, anyAttribute?))
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `name` | `NCName` | — |
| `ref` | `QName` | — |

W3C XSD 1.1 Structures · [3.6 Attribute Group Definitions](/reference/standards/xsd-1.1/structures#element-attributeGroup)
