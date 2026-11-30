---
title: "xs:simpleType"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:simpleType name=\"Status\"><xs:restriction base=\"xs:string\">\n    <xs:enumeration value=\"draft\"\/>\n    <xs:enumeration value=\"published\"\/>\n  <\/xs:restriction><\/xs:simpleType>\n  <xs:element name=\"status\" type=\"Status\"\/>\n<\/xs:schema>","inputXml":"<status>draft<\/status>","inlineResources":{}}
const otherXml = "<status>pending<\/status>"
</script>

# xs:simpleType

Name or define a datatype for text or an attribute value.

[XSD reference](/reference/xsd-reference/)

## When to use it

Define a simple type with a restriction, list, or union. Put a reusable named type at the top level, or place an anonymous type in an element or attribute declaration.

## Try it

The type names the allowed status values. Try a third spelling.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, (restriction | list | union))
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `final` | `(#all \| List of (list \| union \| restriction \| extension))` | — |
| `id` | `ID` | — |
| `name` | `NCName` | — |

W3C XSD 1.1 Structures · [3.16 Simple Type Definitions](/reference/standards/xsd-1.1/structures#element-simpleType)
