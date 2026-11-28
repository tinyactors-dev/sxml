---
title: file:read-text
outline: [2, 3]
---

# file:read-text

<span class="ref-badge ref-complete">Complete</span>

Reads a whole file as one string. It decodes UTF-8 unless the file starts with a byte order mark or you name an encoding, and turns CR and CRLF line ends into newlines.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-read-text)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:read-text($file as xs:string, $options as (xs:string | map(*))? := ()) as xs:string
```

## When to use it

Use it for text files a query processes as text: CSV, JSON, logs, templates. For XML to navigate use `fn:doc`; for a sequence of lines use `file:read-text-lines`.

## Examples

### Read back what was written

```xquery
file:write-text("todo.txt", "ship order 42"), file:read-text("todo.txt")
```

sxml prints:

```text
"ship order 42"
```

### Line ends are normalized unless you ask not to

```xquery
file:write-text("dos.txt", "a&#13;&#10;b"),
string-length(file:read-text("dos.txt")), string-length(file:read-text("dos.txt", { "normalize-newlines": false() }))
```

sxml prints:

```text
3
4
```

### A named encoding

```xquery
file:write-text("latin.txt", "Zoë", "ISO-8859-1"), file:read-text("latin.txt", "iso-8859-1")
```

sxml prints:

```text
"Zoë"
```

### Bytes that do not decode

```xquery
file:write-binary("bad.txt", xs:hexBinary("41FF42")), file:read-text("bad.txt")
```

raises `err:io-error`.

## Notes

- With `{ "fallback": true() }` a byte sequence that does not decode, or a character XML does not allow, becomes U+FFFD instead of raising `file:io-error`.
- The second argument may be an encoding name or an options map with `encoding`, `normalize-newlines` and `fallback`. A byte order mark is not part of the result, unless you name an encoding it does not belong to: under `ISO-8859-1` a UTF-8 mark is read as the three characters `ï»¿`.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:read-text)`): 20 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 1 not run here

## See also

[file:read-text-lines](/reference/file/read-text-lines), [file:read-binary](/reference/file/read-binary), [file:write-text](/reference/file/write-text), [fn:unparsed-text](/reference/fn/unparsed-text), [bin:infer-encoding](/reference/bin/infer-encoding)
