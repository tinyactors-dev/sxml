---
title: "xs:fractionDigits"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\"><xs:simpleType>\n    <xs:restriction base=\"xs:decimal\">\n      <xs:fractionDigits value=\"2\"\/>\n    <\/xs:restriction>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<value>12.500<\/value>","inlineResources":{}}
const otherXml = "<value>12.501<\/value>"
</script>

# xs:fractionDigits

Cap the number of decimal digits needed after the decimal point.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:fractionDigits` for values representable with at most a given number of fractional digits. For an exact display format, choose a lexical rule as well.

## Try it

12.500 represents a value that needs only one fractional digit. The failing amount needs three.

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
| `value` | `nonNegativeInteger` | — |

W3C XSD 1.1 Datatypes · [4.3.12 fractionDigits](/reference/standards/xsd-1.1/datatypes#element-fractionDigits)
