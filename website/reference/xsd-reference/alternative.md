---
title: "xs:alternative"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:complexType name=\"Number\"><xs:simpleContent><xs:extension base=\"xs:integer\">\n    <xs:attribute name=\"kind\" type=\"xs:string\"\/>\n  <\/xs:extension><\/xs:simpleContent><\/xs:complexType>\n  <xs:complexType name=\"Text\"><xs:simpleContent><xs:extension base=\"xs:string\">\n    <xs:attribute name=\"kind\" type=\"xs:string\"\/>\n  <\/xs:extension><\/xs:simpleContent><\/xs:complexType>\n  <xs:element name=\"value\">\n    <xs:alternative test=\"@kind = 'number'\" type=\"Number\"\/>\n    <xs:alternative type=\"Text\"\/>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<value kind=\"number\">7<\/value>","inlineResources":{}}
const otherXml = "<value kind=\"number\">seven<\/value>"
</script>

# xs:alternative

Choose the validation type using an XPath test.

[XSD reference](/reference/xsd-reference/)

## When to use it

Place alternatives under an element declaration. XSD checks the tests in order and selects the first match. An alternative without a test supplies a default.

## Try it

The attribute selects the integer variant. Change the text to a word or change the attribute to select the text fallback.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (simpleType | complexType)?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `test` | `an XPath expression` | — |
| `type` | `QName` | — |
| `xpathDefaultNamespace` | `(anyURI \| (##defaultNamespace \| ##targetNamespace \| ##local))` | — |

W3C XSD 1.1 Structures · [3.12 Type Alternatives](/reference/standards/xsd-1.1/structures#element-alternative)
