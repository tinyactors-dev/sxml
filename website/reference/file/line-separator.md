---
title: file:line-separator
outline: [2, 3]
---

# file:line-separator

<span class="ref-badge ref-complete">Complete</span>

Returns the line end of this operating system: a newline (`&#10;`) on Linux and macOS, a carriage return and newline on Windows.

- **Specification:** [EXPath File Module 4.0, System Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-line-separator)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:line-separator() as xs:string
```

## When to use it

It is the line end `file:write-text-lines` and `file:append-text-lines` write. Use it when you build multi-line text yourself and want the platform's convention; for files that must be the same everywhere, write `&#10;` explicitly.

## Examples

### On Linux and macOS

```xquery
string-to-codepoints(file:line-separator())
```

sxml prints:

```text
10
```

### What the line functions write

```xquery
file:write-text-lines("a.txt", ("x", "y")), file:read-text("a.txt") eq "x" || file:line-separator() || "y" || file:line-separator()
```

sxml prints:

```text
true()
```

## Notes

- Reading needs no such care: `file:read-text` turns CR and CRLF into newlines, and `file:read-text-lines` splits at any of them.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:line-separator)`): 2 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[file:write-text-lines](/reference/file/write-text-lines), [file:append-text-lines](/reference/file/append-text-lines), [file:read-text-lines](/reference/file/read-text-lines), [file:dir-separator](/reference/file/dir-separator)
