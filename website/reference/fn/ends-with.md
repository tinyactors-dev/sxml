---
title: fn:ends-with
outline: [2, 3]
---

# fn:ends-with

<span class="ref-badge ref-complete">Complete</span>

Tests whether a string ends with another, by codepoints or under a collation.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions based on substring matching](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-ends-with)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:ends-with(
  $value as xs:string?,
  $substring as xs:string?,
  $collation as xs:string? := fn:default-collation()
) as xs:boolean
```

## When to use it

Use it for suffixes such as file extensions or domain names. When the case of the suffix may vary, pass a case-insensitive collation rather than lower-casing the string.

## Examples

### A suffix test

```xquery
ends-with("report.xml", ".xml"), ends-with("report.xml", ".json")
```

sxml prints:

```text
true()
false()
```

### File names of one kind

With `$files` bound to:

```xquery
("a.xml", "b.XML", "c.json")
```

```xquery
$files[ends-with(., ".xml", "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")]
```

sxml prints:

```text
"a.xml"
"b.XML"
```

## Notes

- Every string ends with `""`, and an empty sequence counts as `""`, so `ends-with($name, ())` is true.

## Conformance

- **W3C QT4 test suite** (`fn-ends-with`): 70 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[fn:starts-with](/reference/fn/starts-with), [fn:contains](/reference/fn/contains), [fn:substring-after-last](/reference/fn/substring-after-last), [fn:matches](/reference/fn/matches)
