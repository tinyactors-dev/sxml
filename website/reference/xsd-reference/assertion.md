---
title: "xs:assertion"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType><xs:restriction base=\"xs:integer\">\n    <xs:assertion test=\"$value mod 5 = 0\"\/>\n  <\/xs:restriction><\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>15<\/value>","inlineResources":{}}
const otherXml = "<value>16<\/value>"
</script>

# xs:assertion

Use XPath to restrict a simple type's value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:assertion` in a simple-type restriction. The XPath test accesses the typed value through `$value`. Use `xs:assert` in a complex type when you need the surrounding element and its fields.

## Try it

The rule accepts integer multiples of five. Run the valid sample and then try a nearby integer.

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
| `test` | `an XPath expression` | — |
| `xpathDefaultNamespace` | `(anyURI \| (##defaultNamespace \| ##targetNamespace \| ##local))` | — |

W3C XSD 1.1 Datatypes · [4.3.13 Assertions](/reference/standards/xsd-1.1/datatypes#element-assertion)
