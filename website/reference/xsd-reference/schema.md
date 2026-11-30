---
title: "xs:schema"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\" targetNamespace=\"urn:catalog\" elementFormDefault=\"qualified\">\n  <xs:element name=\"catalog\"><xs:complexType><xs:sequence>\n    <xs:element name=\"item\" type=\"xs:string\"\/>\n  <\/xs:sequence><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<catalog xmlns=\"urn:catalog\"><item>Tea<\/item><\/catalog>","inlineResources":{}}
const otherXml = "<catalog xmlns=\"urn:catalog\"><item xmlns=\"\">Tea<\/item><\/catalog>"
</script>

# xs:schema

Set the target namespace and assemble schema declarations.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:schema` as the document element of an XSD file. Its `targetNamespace` applies to global declarations. Set `elementFormDefault` when local declarations should also use that namespace.

## Try it

The root and child both belong to the target namespace in the passing sample. The other input unqualifies the child.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
((include | import | redefine | override | annotation)*, (defaultOpenContent, annotation*)?, ((simpleType | complexType | group | attributeGroup | element | attribute | notation), annotation*)*)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `attributeFormDefault` | `(qualified \| unqualified)` | `unqualified` |
| `blockDefault` | `(#all \| List of (extension \| restriction \| substitution))` | `''` |
| `defaultAttributes` | `QName` | — |
| `xpathDefaultNamespace` | `(anyURI \| (##defaultNamespace \| ##targetNamespace \| ##local))` | `##local` |
| `elementFormDefault` | `(qualified \| unqualified)` | `unqualified` |
| `finalDefault` | `(#all \| List of (extension \| restriction \| list \| union))` | `''` |
| `id` | `ID` | — |
| `targetNamespace` | `anyURI` | — |
| `version` | `token` | — |
| `xml:lang` | `language` | — |

W3C XSD 1.1 Structures · [3.17 Schemas as a Whole](/reference/standards/xsd-1.1/structures#element-schema)
