---
title: "xs:selector"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"items\"><xs:complexType><xs:choice maxOccurs=\"unbounded\">\n    <xs:element name=\"entry\"><xs:complexType><xs:attribute name=\"code\" type=\"xs:string\"\/><\/xs:complexType><\/xs:element>\n    <xs:element name=\"aside\"><xs:complexType><xs:attribute name=\"code\" type=\"xs:string\"\/><\/xs:complexType><\/xs:element>\n  <\/xs:choice><\/xs:complexType>\n    <xs:unique name=\"entryCodes\"><xs:selector xpath=\"entry\"\/><xs:field xpath=\"@code\"\/><\/xs:unique>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<items><entry code=\"a\"\/><aside code=\"a\"\/><\/items>","inlineResources":{}}
const otherXml = "<items><entry code=\"a\"\/><entry code=\"a\"\/><\/items>"
</script>

# xs:selector

Choose the rows checked by an identity constraint.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use a selector inside `xs:key`, `xs:unique`, or `xs:keyref`. Its restricted XPath selects candidate elements relative to the element that owns the identity constraint.

## Try it

The selector checks `entry` rows only. An `aside` can reuse the same code. A second entry with that code fails.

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
| `xpath` | `a subset of XPath expression, see below` | — |
| `xpathDefaultNamespace` | `(anyURI \| (##defaultNamespace \| ##targetNamespace \| ##local))` | — |

W3C XSD 1.1 Structures · [3.11 Identity-constraint Definitions](/reference/standards/xsd-1.1/structures#element-selector)
