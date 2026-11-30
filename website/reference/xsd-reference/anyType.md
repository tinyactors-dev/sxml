---
title: "xs:anyType"
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"payload\" type=\"xs:anyType\"\/>\n<\/xs:schema>","inputXml":"<payload flag=\"on\">Text <extra\/><\/payload>","inlineResources":{}}
const otherXml = "<unknown flag=\"on\">Text <extra\/><\/unknown>"
</script>

# xs:anyType

Accept mixed text, child elements, and attributes in an open element.

[XSD reference](/reference/xsd-reference/)

## When to use it

An element with no declared type uses `xs:anyType` by default. Use it when you know the container's name and intentionally leave its internal structure open. Its wildcards use lax validation, so declarations that are available can still apply.

## Try it

The payload can mix text with nested markup. The invalid preset changes the root name, which still needs a declaration.

<BookExercise :config="example" :alternate-xml="otherXml" expanded />

W3C XSD 1.1 Structures · [3.4.7 Built-in Complex Type Definition](/reference/standards/xsd-1.1/structures#builtin-ctd)
