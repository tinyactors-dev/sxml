---
title: "xs:list"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"counts\"><xs:simpleType>\n    <xs:list itemType=\"xs:positiveInteger\"\/>\n  <\/xs:simpleType><\/xs:element>\n<\/xs:schema>","inputXml":"<counts>2  5 7<\/counts>","inlineResources":{}}
const otherXml = "<counts>2 0 7<\/counts>"
</script>

# xs:list

Parse whitespace-separated text into typed items.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:list` when a single simple value contains several items of one type. Validation checks every item and treats runs of whitespace as separators.

## Try it

The first input contains three positive integers. The second contains a zero.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
(annotation?, simpleType?)
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `id` | `ID` | — |
| `itemType` | `QName` | — |

W3C XSD 1.1 Structures · [3.16 Simple Type Definitions](/reference/standards/xsd-1.1/structures#element-list)
