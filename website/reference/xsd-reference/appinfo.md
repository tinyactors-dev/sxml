---
title: "xs:appinfo"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"quantity\" type=\"xs:integer\">\n    <xs:annotation><xs:appinfo>\n      <ui:widget xmlns:ui=\"urn:example:form\">stepper<\/ui:widget>\n    <\/xs:appinfo><\/xs:annotation>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<quantity>2<\/quantity>","inlineResources":{}}
const otherXml = "<quantity>15<\/quantity>"
</script>

# xs:appinfo

Give downstream tools machine-readable schema metadata.

[XSD reference](/reference/xsd-reference/)

## When to use it

Put tool-specific metadata inside `xs:appinfo`. A form generator might read a widget hint. Standard XSD validation continues to follow the declared type.

## Try it

Both values validate under the integer type. Changing the widget hint alters only the metadata for tools that choose to read it.

<BookExercise :config="example" :alternate-xml="otherXml" alternate-is-valid expanded />

## Child elements

The schema's child model uses `?` for optional, `*` for zero or more, and `+` for one or more.

```text
({any})*
```

## Schema attributes

| Attribute | Value | Default |
| --- | --- | --- |
| `source` | `anyURI` | — |

W3C XSD 1.1 Structures · [3.15 Annotations](/reference/standards/xsd-1.1/structures#element-appinfo)
