---
title: "xs:unique"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"items\"><xs:complexType><xs:sequence>\n    <xs:element name=\"item\" maxOccurs=\"unbounded\"><xs:complexType>\n      <xs:attribute name=\"code\" type=\"xs:string\"\/>\n    <\/xs:complexType><\/xs:element>\n  <\/xs:sequence><\/xs:complexType>\n    <xs:unique name=\"codes\"><xs:selector xpath=\"item\"\/><xs:field xpath=\"@code\"\/><\/xs:unique>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<items><item code=\"a\"\/><item\/><item code=\"b\"\/><\/items>","inlineResources":{}}
const otherXml = "<items><item code=\"a\"\/><item\/><item code=\"a\"\/><\/items>"
</script>

# xs:unique

Require distinct values wherever selected fields are present.

[XSD reference](/reference/xsd-reference/)

## When to use it

Place `xs:unique` under the element that defines the scope. Its selector finds rows and its fields identify their comparable values. Rows with missing fields do not contribute a tuple.

## Try it

Two rows have different codes and one has no code. Add a duplicate code to see the uniqueness error.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (selector, field+)?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `name` | `NCName` | — |
| `ref` | `QName` | — |

W3C XSD 1.1 Structures · [3.11 Identity-constraint Definitions](/reference/standards/xsd-1.1/structures#element-unique)
