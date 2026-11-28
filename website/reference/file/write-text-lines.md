---
title: file:write-text-lines
outline: [2, 3]
---

# file:write-text-lines

<span class="ref-badge ref-complete">Complete</span>

Writes a sequence of strings to a file, one per line, each followed by the operating system's line separator, replacing what was there.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-write-text-lines)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:write-text-lines(
  $file as xs:string,
  $lines as xs:string*,
  $encoding as xs:string? := 'UTF-8'
) as empty-sequence()
```

## When to use it

Use it for line-oriented output (a list of identifiers, a log, a simple report); `file:read-text-lines` reads such a file back into the same sequence, as long as no string holds a line end itself. To add lines to a file, use `file:append-text-lines`.

## Examples

### A round trip

```xquery
file:write-text-lines("ids.txt", ("A1", "B2", "C3")), file:read-text-lines("ids.txt")
```

sxml prints:

```text
"A1"
"B2"
"C3"
```

### The last line is terminated too

```xquery
file:write-text-lines("ids.txt", ("A1", "B2")),
file:read-text("ids.txt") eq "A1" || file:line-separator() || "B2" || file:line-separator()
```

sxml prints:

```text
true()
```

### Numbers must be made strings first

```xquery
file:write-text-lines("n.txt", (1 to 3) ! string()), file:read-text-lines("n.txt")
```

sxml prints:

```text
"1"
"2"
"3"
```

## Notes

- The separator is `file:line-separator()`: a newline on Linux and macOS, a carriage return and newline on Windows. An empty sequence writes an empty file.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:write-text-lines)`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[file:read-text-lines](/reference/file/read-text-lines), [file:append-text-lines](/reference/file/append-text-lines), [file:write-text](/reference/file/write-text), [file:line-separator](/reference/file/line-separator)
