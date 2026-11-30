---
title: "xs:boolean"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"paid\" type=\"xs:boolean\"\/>\n<\/xs:schema>","inputXml":"<paid>1<\/paid>","inlineResources":{}}
const otherXml = "<paid>True<\/paid>"
</script>

# xs:boolean

Validate an on/off flag with two possible values.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:boolean` for a flag. The accepted spellings are `true`, `false`, `1`, and `0`. They represent two values, so `1` and `true` are equivalent. Spellings are case-sensitive.

## Try it

The valid preset uses `1`. The invalid preset uses `True`. Change it to lowercase and run the validation again.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. [`whiteSpace`](/reference/xsd-reference/whiteSpace), [`pattern`](/reference/xsd-reference/pattern), [`assertions`](/reference/xsd-reference/assertion)

## Datatype properties

| Property | Value |
| --- | --- |
| ordered | false |
| bounded | false |
| cardinality | finite |
| numeric | false |

W3C XSD 1.1 Datatypes · [3.3.2 boolean](/reference/standards/xsd-1.1/datatypes#boolean)
