---
title: "xs:import"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\" xmlns:m=\"urn:money\">\n  <xs:import namespace=\"urn:money\" schemaLocation=\"money.xsd\"\/>\n  <xs:element name=\"price\" type=\"m:Amount\"\/>\n<\/xs:schema>","inputXml":"<price>12.50<\/price>","inlineResources":{"money.xsd":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\" targetNamespace=\"urn:money\">\n  <xs:simpleType name=\"Amount\"><xs:restriction base=\"xs:decimal\"\/><\/xs:simpleType>\n<\/xs:schema>"}}
const otherXml = "<price>free<\/price>"
</script>

# xs:import

Use schema components from a different namespace.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:import` to make components from another namespace available. Bind a prefix for that namespace where you use the imported type or declaration.

## Try it

The imported money type defines the price as a decimal. Try the input containing a word.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

### Included file `money.xsd`

```xml
<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema" targetNamespace="urn:money">
  <xs:simpleType name="Amount"><xs:restriction base="xs:decimal"/></xs:simpleType>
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
| `namespace` | `anyURI` | — |
| `schemaLocation` | `anyURI` | — |

W3C XSD 1.1 Structures · [4.2 Layer 2: Schema Documents, Namespaces and Composition](/reference/standards/xsd-1.1/structures#element-import)
