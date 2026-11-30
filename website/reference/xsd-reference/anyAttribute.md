---
title: "xs:anyAttribute"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"item\"><xs:complexType>\n    <xs:anyAttribute namespace=\"urn:plugins\" processContents=\"skip\"\/>\n  <\/xs:complexType><\/xs:element>\n<\/xs:schema>","inputXml":"<item xmlns:p=\"urn:plugins\" p:color=\"blue\"\/>","inlineResources":{}}
const otherXml = "<item color=\"blue\"\/>"
</script>

# xs:anyAttribute

Allow attributes through a wildcard.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:anyAttribute` when a type accepts extension attributes. You can name a permitted namespace and require a declaration, use one when available, or skip validation of the wildcard attributes.

## Try it

The wildcard accepts the prefixed attribute. Remove the prefix to place the attribute outside the permitted namespace.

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
| `namespace` | `((##any \| ##other) \| List of (anyURI \| (##targetNamespace \| ##local)) )` | — |
| `notNamespace` | `List of (anyURI \| (##targetNamespace \| ##local))` | — |
| `notQName` | `List of (QName \| ##defined)` | — |
| `processContents` | `(lax \| skip \| strict)` | `strict` |

W3C XSD 1.1 Structures · [3.10 Wildcards](/reference/standards/xsd-1.1/structures#element-anyAttribute)
