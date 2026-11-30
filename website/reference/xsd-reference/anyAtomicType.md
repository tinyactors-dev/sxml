---
title: "xs:anyAtomicType"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:anyAtomicType\"\/>\n<\/xs:schema>","inputXml":"<value>plain text<\/value>","inlineResources":{}}
const otherXml = "<value><child\/><\/value>"
</script>

# xs:anyAtomicType

Refer to the root of the atomic datatype hierarchy.

[XSD reference](/reference/xsd-reference/)

## When to use it

`xs:anyAtomicType` is the common ancestor of primitive types such as `xs:boolean`, `xs:decimal`, and `xs:string`. It also describes type relationships in schema-aware XPath and XQuery. Direct use as an element's type allows simple text.

## Try it

Run the text sample, then test an element with nested markup.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

W3C XSD 1.1 Datatypes · [3.2.2 anyAtomicType](/reference/standards/xsd-1.1/datatypes#anyAtomicType)
