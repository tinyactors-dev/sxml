---
title: file:write-text
outline: [2, 3]
---

# file:write-text

<span class="ref-badge ref-complete">Complete</span>

Writes a string to a file exactly as it is, in UTF-8 or the encoding you name, replacing what was there. Nothing is escaped or serialized.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-write-text)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:write-text(
  $file as xs:string,
  $value as xs:string,
  $encoding as xs:string? := 'UTF-8'
) as empty-sequence()
```

## When to use it

Use it for text you built yourself: CSV, a log, a script, Markdown. To save a node or a map use `file:write`, which serializes it; to add to a file instead of replacing it, use `file:append-text`.

## Examples

### Written and read back

```xquery
file:write-text("prices.csv", "sku,price&#10;A1,3.50&#10;"), file:read-text("prices.csv")
```

sxml prints:

```text
"sku,price
A1,3.50
"
```

### Another encoding changes the bytes

```xquery
file:write-text("name.txt", "Zoë"), file:size("name.txt"),
file:write-text("name.txt", "Zoë", "ISO-8859-1"), file:size("name.txt")
```

sxml prints:

```text
4
3
```

### An encoding sxml does not know

```xquery
file:write-text("name.txt", "Zoë", "EBCDIC")
```

raises `err:unknown-encoding`.

## Notes

- sxml supports UTF-8, UTF-16, UTF-16BE, UTF-16LE, ISO-8859-1 and US-ASCII, matched case-insensitively. A character the encoding cannot represent raises `file:io-error`; `UTF-16` writes a byte order mark.
- The parent directory must exist (`file:no-dir` otherwise).

## Conformance

- **W3C QT4 test suite** (`expath-file (file:write-text)`): 11 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[file:write](/reference/file/write), [file:write-text-lines](/reference/file/write-text-lines), [file:append-text](/reference/file/append-text), [file:read-text](/reference/file/read-text)
