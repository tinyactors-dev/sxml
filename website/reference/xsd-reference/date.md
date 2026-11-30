---
title: xs:date
---

<script setup>
const example = {"engine":"xsd","program":"<xs:schema xmlns:xs=\"http:\/\/www.w3.org\/2001\/XMLSchema\">\n  <xs:element name=\"due\" type=\"xs:date\"\/>\n<\/xs:schema>","inputXml":"<due>2024-02-29<\/due>"}
const invalidXml = "<due>2025-02-29<\/due>"
</script>

# xs:date

Validate a calendar date with an optional timezone.

[XSD reference](/reference/xsd-reference/)

## When to use it

Use `xs:date` when you need a Gregorian calendar day, such as a due date. A date can end with `Z` or a timezone offset. Calendar rules apply, including leap years.

## Try it

The valid input uses a leap day. The invalid preset changes only the year. Try appending `Z` to the valid date.

<BookExercise :config="example" :invalid-xml="invalidXml" expanded />

## Constraining facets

XSD 1.1 lists these facets for this type, including any fixed or inherited constraints. `whiteSpace`, `explicitTimezone`, `pattern`, `enumeration`, `maxInclusive`, `maxExclusive`, `minInclusive`, `minExclusive`, `assertions`

W3C XSD 1.1 Datatypes · [3.3.9 date](/reference/standards/xsd-1.1/datatypes#date)
