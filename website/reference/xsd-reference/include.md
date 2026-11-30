---
title: "xs:include"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:include schemaLocation=\"types.xsd\"\/>\n  <xs:element name=\"sku\" type=\"Sku\"\/>\n<\/xs:schema>","inputXml":"<sku>A10<\/sku>","inlineResources":{"types.xsd":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:simpleType name=\"Sku\"><xs:restriction base=\"xs:string\">\n    <xs:length value=\"3\"\/>\n  <\/xs:restriction><\/xs:simpleType>\n<\/xs:schema>"}}
const otherXml = "<sku>A1<\/sku>"
</script>

# xs:include

Assemble schema documents for the same target namespace.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:include` to split one vocabulary into several files. The included schema can have the same target namespace or omit it and adopt that of the including schema.

## Try it

The schema gets the SKU type from the included file shown below. Try the shorter invalid input.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

### Included file `types.xsd`

```xml
<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:simpleType name="Sku"><xs:restriction base="xs:string">
    <xs:length value="3"/>
  </xs:restriction></xs:simpleType>
</xs:schema>
```

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `schemaLocation` | `anyURI` | — |

W3C XSD 1.1 Structures · [4.2 Layer 2: Schema Documents, Namespaces and Composition](/reference/standards/xsd-1.1/structures#element-include)
