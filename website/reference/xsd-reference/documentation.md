---
title: "xs:documentation"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"dueDate\" type=\"xs:date\">\n    <xs:annotation>\n      <xs:documentation xml:lang=\"en\">Last day to pay the invoice.<\/xs:documentation>\n    <\/xs:annotation>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<dueDate>2026-12-01<\/dueDate>","inlineResources":{}}
const otherXml = "<dueDate>2026-12-31<\/dueDate>"
</script>

# xs:documentation

Document a schema declaration for its readers.

[XSD reference](/reference/xsd-reference/)

## When to use it

Add `xs:documentation` within an annotation to describe a declaration. Use `xml:lang` for the language and `source` to point to further material.

## Try it

Both valid presets use dates. The annotation supplies human-readable context for that field.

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
| `xml:lang` | `language` | — |

W3C XSD 1.1 Structures · [3.15 Annotations](/reference/standards/xsd-1.1/structures#element-documentation)
