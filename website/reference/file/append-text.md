---
title: file:append-text
outline: [2, 3]
---

# file:append-text

<span class="ref-badge ref-complete">Complete</span>

Adds a string to the end of a file exactly as it is, creating the file if it is missing. The string is encoded in UTF-8 unless you name another encoding.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-append-text)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:append-text(
  $file as xs:string,
  $value as xs:string,
  $encoding as xs:string? := 'UTF-8'
) as empty-sequence()
```

## When to use it

Use it for logs and other text that grows over a run. It adds no line end; `file:append-text-lines` does, one per string.

## Examples

### Two calls, one file

```xquery
file:append-text("todo.txt", "ship order 42"), file:append-text("todo.txt", ", bill it"),
file:read-text("todo.txt")
```

sxml prints:

```text
"ship order 42, bill it"
```

### No escaping

```xquery
file:append-text("rule.txt", "total < 100"), file:read-text("rule.txt")
```

sxml prints:

```text
"total < 100"
```

### The directory must exist

```xquery
file:append-text("logs/run.log", "started")
```

raises `err:no-dir`.

## Notes

- Append in the encoding the file already has; nothing checks it. sxml supports UTF-8, UTF-16, UTF-16BE, UTF-16LE, ISO-8859-1 and US-ASCII (names in any case, and a few aliases such as `latin1`), and raises `file:unknown-encoding` for others.
- A byte order mark can be written at the start of an empty file. Appending to a non-empty file adds no byte order mark.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:append-text)`): 11 passed, 1 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

::: details Test suite discrepancies

- `expath-file/EXPath-file-appendText3-002` (XP40 XQ40, fail). The UTF-16 alternatives omit a big-endian stream with a single leading BOM, which is the stream sxml produces.

:::

## See also

[file:append-text-lines](/reference/file/append-text-lines), [file:append](/reference/file/append), [file:write-text](/reference/file/write-text), [file:read-text](/reference/file/read-text)
