---
title: "xs:any"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"extensions\"><xs:complexType><xs:sequence>\n    <xs:any namespace=\"urn:plugins\" processContents=\"skip\" maxOccurs=\"unbounded\"\/>\n  <\/xs:sequence><\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<extensions xmlns:p=\"urn:plugins\"><p:chart\/><\/extensions>","inlineResources":{}}
const otherXml = "<extensions><chart\/><\/extensions>"
</script>

# xs:any

Allow child elements through a wildcard.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:any` at a chosen position in a content model when extension elements can come from other vocabularies. Set `namespace` to limit the permitted names and `processContents` to control validation.

## Try it

The first child uses the permitted extension namespace. The other preset places the child in no namespace.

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
| `maxOccurs` | `(nonNegativeInteger \| unbounded)` | `1` |
| `minOccurs` | `nonNegativeInteger` | `1` |
| `namespace` | `((##any \| ##other) \| List of (anyURI \| (##targetNamespace \| ##local)) )` | — |
| `notNamespace` | `List of (anyURI \| (##targetNamespace \| ##local))` | — |
| `notQName` | `List of (QName \| (##defined \| ##definedSibling))` | — |
| `processContents` | `(lax \| skip \| strict)` | `strict` |

W3C XSD 1.1 Structures · [3.10 Wildcards](/reference/standards/xsd-1.1/structures#element-any)
