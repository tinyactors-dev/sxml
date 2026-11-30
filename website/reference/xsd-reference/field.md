---
title: "xs:field"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"routes\"><xs:complexType><xs:sequence>\n    <xs:element name=\"route\" maxOccurs=\"unbounded\"><xs:complexType>\n      <xs:attribute name=\"from\" type=\"xs:string\"\/>\n      <xs:attribute name=\"to\" type=\"xs:string\"\/>\n    <\/xs:complexType><\/xs:element>\n  <\/xs:sequence><\/xs:complexType>\n    <xs:key name=\"routeIds\"><xs:selector xpath=\"route\"\/><xs:field xpath=\"@from\"\/><xs:field xpath=\"@to\"\/><\/xs:key>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<routes><route from=\"a\" to=\"b\"\/><route from=\"a\" to=\"c\"\/><\/routes>","inlineResources":{}}
const otherXml = "<routes><route from=\"a\" to=\"b\"\/><route from=\"a\" to=\"b\"\/><\/routes>"
</script>

# xs:field

Choose one value from each row of an identity constraint.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:field` to select a value relative to one row chosen by the selector. Several fields form a tuple, so each individual field may repeat.

## Try it

A route is identified by its origin and destination together. Reusing an origin works. Repeating the entire route fails.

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

W3C XSD 1.1 Structures · [3.11 Identity-constraint Definitions](/reference/standards/xsd-1.1/structures#element-field)
