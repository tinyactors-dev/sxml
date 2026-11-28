---
title: fn:substring-after-last
outline: [2, 3]
---

# fn:substring-after-last

<span class="ref-badge ref-complete">Complete</span>

Returns the part of a string after the last occurrence of a separator, or `""` when the separator does not occur.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions based on substring matching](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-substring-after-last)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:substring-after-last(
  $value as xs:string?,
  $substring as xs:string?,
  $collation as xs:string? := fn:default-collation()
) as xs:string
```

## When to use it

Use it to take the last field: the file name of a path, the extension of a file name, the local part of a URI. Before XPath 4.0 this was `tokenize($s, "/")[last()]`.

## Examples

### File name and extension

```xquery
substring-after-last("docs/guide/intro.xml", "/"), substring-after-last("archive.tar.gz", ".")
```

sxml prints:

```text
"intro.xml"
"gz"
```

### No separator, nothing

```xquery
substring-after-last("README", ".")
```

sxml prints:

```text
""
```

### Under a collation

```xquery
substring-after-last("A-b-B-c", "b",
  "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")
```

sxml prints:

```text
"-c"
```

## Notes

- A missing separator gives `""`, not the whole string; with an empty separator the result is `""` too.

## Conformance

- **W3C QT4 test suite** (`fn-substring-after-last`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:substring-before-last](/reference/fn/substring-before-last), [fn:substring-after](/reference/fn/substring-after), [fn:tokenize](/reference/fn/tokenize), [fn:ends-with](/reference/fn/ends-with)
