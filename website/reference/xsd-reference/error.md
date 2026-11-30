---
title: "xs:error"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"entry\">\n    <xs:alternative test=\"@allowed = 'yes'\">\n      <xs:complexType><xs:simpleContent><xs:extension base=\"xs:integer\">\n        <xs:attribute name=\"allowed\" type=\"xs:string\"\/>\n      <\/xs:extension><\/xs:simpleContent><\/xs:complexType>\n    <\/xs:alternative>\n    <xs:alternative type=\"xs:error\"\/>\n  <\/xs:element>\n<\/xs:schema>","inputXml":"<entry allowed=\"yes\">7<\/entry>","inlineResources":{}}
const otherXml = "<entry allowed=\"no\">7<\/entry>"
</script>

# xs:error

Deliberately reject every value assigned to a type.

[XSD reference](/reference/xsd-reference/)

## When to use it

`xs:error` has an empty value space. Use it as a fallback in conditional type assignment to reject cases that match none of your accepted alternatives.

## Try it

The true branch picks an integer. Changing the flag selects `xs:error` and rejects the same number.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

W3C XSD 1.1 Structures · [3.16.7.3 xs:error](/reference/standards/xsd-1.1/structures#xsd-error)
