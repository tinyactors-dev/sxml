---
title: "xs:totalDigits"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:decimal\">\n      <xs:totalDigits value=\"3\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>12.300<\/value>","inlineResources":{}}
const otherXml = "<value>12.34<\/value>"
</script>

# xs:totalDigits

Cap the number of decimal digits required to represent a value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:totalDigits` to restrict decimal precision. The sign and decimal point are outside the count. Insignificant zeroes in a spelling do not add digits to the represented value.

## Try it

The first spelling represents 12.3, which needs three digits. The other value needs four.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `fixed` | `boolean` | `false` |
| `id` | `ID` | — |
| `value` | `positiveInteger` | — |

W3C XSD 1.1 Datatypes · [4.3.11 totalDigits](/reference/standards/xsd-1.1/datatypes#element-totalDigits)
