---
title: fn:substring-before-last
outline: [2, 3]
---

# fn:substring-before-last

<span class="ref-badge ref-complete">Complete</span>

Returns the part of a string before the last occurrence of a separator, or `""` when the separator does not occur.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions based on substring matching](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-substring-before-last)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:substring-before-last(
  $value as xs:string?,
  $substring as xs:string?,
  $collation as xs:string? := fn:default-collation()
) as xs:string
```

## When to use it

Use it to drop the last field: the file name from a path, the extension from a file name. Before XPath 4.0 this needed `replace` with a regular expression or a recursive function.

## Examples

### The directory of a path, a name without its extension

```xquery
substring-before-last("docs/guide/intro.xml", "/"), substring-before-last("archive.tar.gz", ".")
```

sxml prints:

```text
"docs/guide"
"archive.tar"
```

### Overlapping occurrences: the last one that starts

```xquery
substring-before-last("aaa", "aa")
```

sxml prints:

```text
"a"
```

### No separator, nothing

```xquery
substring-before-last("intro", ".")
```

sxml prints:

```text
""
```

## Notes

- A missing separator gives `""`, not the whole string: a file name without an extension disappears. Guard with `contains` when that can happen.

## Conformance

- **W3C QT4 test suite** (`fn-substring-before-last`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:substring-after-last](/reference/fn/substring-after-last), [fn:substring-before](/reference/fn/substring-before), [fn:tokenize](/reference/fn/tokenize), [fn:replace](/reference/fn/replace)
