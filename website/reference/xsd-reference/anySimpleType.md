---
title: "xs:anySimpleType"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"value\" type=\"xs:anySimpleType\"\/>\n<\/xs:schema>","inputXml":"<value>free text<\/value>","inlineResources":{}}
const otherXml = "<value><child\/><\/value>"
</script>

# xs:anySimpleType

Accept text under the root of the simple-type hierarchy.

[XSD reference](/reference/xsd-reference/)

## When to use it

`xs:anySimpleType` sits below `xs:anyType` and above the atomic and list types. Use it to allow arbitrary simple content in an element that cannot contain child elements.

## Try it

A text payload passes. Try putting an element inside the payload.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

W3C XSD 1.1 Datatypes · [3.2.1 anySimpleType](/reference/standards/xsd-1.1/datatypes#anySimpleType)
