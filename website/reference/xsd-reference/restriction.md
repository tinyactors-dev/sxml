---
title: "xs:restriction"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"percent\"><xs:simpleType><xs:restriction base=\"xs:integer\">\n    <xs:minInclusive value=\"0\"\/>\n    <xs:maxInclusive value=\"100\"\/>\n  <\/xs:restriction><\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<percent>100<\/percent>","inlineResources":{}}
const otherXml = "<percent>101<\/percent>"
</script>

# xs:restriction

Make a simple type by narrowing an existing datatype.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use a simple-type restriction to add facets such as a range, pattern, or enumeration. Every value of the derived type must fit the base type as well.

## Try it

The base type accepts any integer. The restricted type accepts percentages from zero through 100.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (simpleType?, (minExclusive | minInclusive | maxExclusive | maxInclusive | totalDigits | fractionDigits | length | minLength | maxLength | enumeration | whiteSpace | pattern | assertion | explicitTimezone | {any with namespace: ##other})*))
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `base` | `QName` | — |
| `id` | `ID` | — |

W3C XSD 1.1 Structures · [3.16 Simple Type Definitions](/reference/standards/xsd-1.1/structures#element-restriction)
