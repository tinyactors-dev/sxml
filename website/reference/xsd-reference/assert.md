---
title: "xs:assert"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"range\">\n    <xs:complexType>\n      <xs:attribute name=\"start\" type=\"xs:integer\" use=\"required\"\/>\n      <xs:attribute name=\"end\" type=\"xs:integer\" use=\"required\"\/>\n      <xs:assert test=\"@start le @end\"\/>\n    <\/xs:complexType>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<range start=\"2\" end=\"5\"\/>","inlineResources":{}}
const otherXml = "<range start=\"5\" end=\"2\"\/>"
</script>

# xs:assert

Use XPath to check a rule that involves more than one value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Put `xs:assert` in an XSD 1.1 complex type, after its attribute declarations. The XPath expression in `test` runs with the element being validated as its context. The example compares two integer attributes after validating each one.

## Try it

Load the invalid XML to see the comparison fail. Set both attributes to the same integer to check whether the bounds can be equal.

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

W3C XSD 1.1 Structures · [3.13 Assertions](/reference/standards/xsd-1.1/structures#element-assert)
