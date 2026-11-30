---
title: "xs:override"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:override schemaLocation=\"types.xsd\">\n    <xs:simpleType name=\"Code\"><xs:restriction base=\"xs:integer\"\/><\/xs:simpleType>\n  <\/xs:override>\n<\/xs:schema>","inputXml":"<code>123<\/code>","inlineResources":{"types.xsd":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:simpleType name=\"Code\"><xs:restriction base=\"xs:string\"\/><\/xs:simpleType>\n  <xs:element name=\"code\" type=\"Code\"\/>\n<\/xs:schema>"}}
const otherXml = "<code>ABC<\/code>"
</script>

# xs:override

Replace selected definitions while assembling another schema document.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use the XSD 1.1 `xs:override` directive when a schema document needs a replacement for a named component. Other declarations from the supplied document still participate in the assembled schema.

## Try it

The loaded document declares the root. The override changes its type from arbitrary text to an integer, so the word in the failing preset is rejected.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

### Included file `types.xsd`

```xml
<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:simpleType name="Code"><xs:restriction base="xs:string"/></xs:simpleType>
  <xs:element name="code" type="Code"/>
</xs:schema>
```

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation | (simpleType | complexType | group | attributeGroup | element | attribute | notation))*
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `schemaLocation` | `anyURI` | — |

W3C XSD 1.1 Structures · [4.2 Layer 2: Schema Documents, Namespaces and Composition](/reference/standards/xsd-1.1/structures#element-override)
