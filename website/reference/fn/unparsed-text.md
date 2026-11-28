---
title: fn:unparsed-text
outline: [2, 3]
---

# fn:unparsed-text

<span class="ref-badge ref-complete">Complete</span>

Reads a text resource at a URI and returns its whole content as one string, decoded from UTF-8 (or UTF-16, when a byte order mark says so) unless an encoding is given. Nothing is parsed: markup in the file is just characters.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unparsed-text)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:unparsed-text(
  $source as xs:string?,
  $options as (xs:string | map(*))? := {}
) as xs:string?
```

## When to use it

Use it for files that are not XML: a CSS or SQL file to embed, a log to search with `analyze-string`, a template. For a file you want line by line, `unparsed-text-lines` is shorter; for JSON or CSV, `json-doc` and `csv-doc` parse as they read.

## Examples

### Markup is not parsed

```xquery
file:write-text("note.txt", "<b>bold</b>"),
unparsed-text("note.txt")
```

sxml prints:

```text
"<b>bold</b>"
```

### A file in another encoding

```xquery
file:write-binary("latin1.txt", xs:hexBinary("636166E9")),
unparsed-text("latin1.txt", { "encoding": "iso-8859-1" })
```

sxml prints:

```text
"café"
```

### Windows line endings made plain

```xquery
file:write-text("crlf.txt", "a&#13;&#10;b"),
string-length(unparsed-text("crlf.txt")),
string-length(unparsed-text("crlf.txt", { "normalize-newlines": true() }))
```

sxml prints:

```text
4
3
```

### Bytes that are not UTF-8, with no encoding given

```xquery
file:write-binary("latin1.txt", xs:hexBinary("E9")),
unparsed-text("latin1.txt")
```

raises `err:FOUT1200`.

## Notes

- Line endings are kept as they are in the file unless `normalize-newlines` is true. A byte order mark is not part of the result.
- A missing file raises `FOUT1170`. A control character such as U+0001, or bytes that do not decode in the encoding given, raise `FOUT1190`; bytes that are not UTF-8 when no encoding was given raise `FOUT1200`. The `fallback` option replaces what does not decode with U+FFFD instead. The second argument may also be the encoding name alone: `unparsed-text($uri, "iso-8859-1")`.

## Conformance

- **W3C QT4 test suite** (`fn-unparsed-text`): 94 passed, 0 failed, 0 errors, 13 not run

## See also

[fn:unparsed-text-lines](/reference/fn/unparsed-text-lines), [fn:unparsed-text-available](/reference/fn/unparsed-text-available), [fn:unparsed-binary](/reference/fn/unparsed-binary), [fn:json-doc](/reference/fn/json-doc), [fn:csv-doc](/reference/fn/csv-doc), [file:read-text](/reference/file/read-text)
