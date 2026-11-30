---
title: "xs:redefine"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:redefine schemaLocation=\"types.xsd\">\n    <xs:simpleType name=\"Score\"><xs:restriction base=\"Score\">\n      <xs:minInclusive value=\"10\"\/>\n    <\/xs:restriction><\/xs:simpleType>\n  <\/xs:redefine>\n  <xs:element name=\"score\" type=\"Score\"\/>\n<\/xs:schema>","inputXml":"<score>10<\/score>","inlineResources":{"types.xsd":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:simpleType name=\"Score\"><xs:restriction base=\"xs:integer\"\/><\/xs:simpleType>\n<\/xs:schema>"}}
const otherXml = "<score>9<\/score>"
</script>

# xs:redefine

Derive replacements for definitions from an included schema.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:redefine` to adapt a type or group from another schema in the same namespace. A redefined type derives from the original with a base reference using the same name. XSD 1.1 deprecates this construct.

## Try it

The original definition permits any integer. The redefinition requires a score of at least ten.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

### Included file `types.xsd`

```xml
<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:simpleType name="Score"><xs:restriction base="xs:integer"/></xs:simpleType>
</xs:schema>
```

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation | (simpleType | complexType | group | attributeGroup))*
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `schemaLocation` | `anyURI` | — |

W3C XSD 1.1 Structures · [4.2 Layer 2: Schema Documents, Namespaces and Composition](/reference/standards/xsd-1.1/structures#element-redefine)
