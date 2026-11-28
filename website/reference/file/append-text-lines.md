---
title: file:append-text-lines
outline: [2, 3]
---

# file:append-text-lines

<span class="ref-badge ref-complete">Complete</span>

Adds strings to the end of a file, each followed by the operating system's line separator, creating the file if it is missing.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-append-text-lines)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:append-text-lines(
  $file as xs:string,
  $lines as xs:string*,
  $encoding as xs:string? := 'UTF-8'
) as empty-sequence()
```

## When to use it

Use it for a log or any line-oriented file that grows: each call adds complete lines, so `file:read-text-lines` later gives back the strings written, as long as none holds a line end itself.

## Examples

### Lines from two calls

```xquery
file:append-text-lines("audit.log", ("order 42 paid", "order 42 shipped")),
file:append-text-lines("audit.log", "order 43 paid"),
file:read-text-lines("audit.log")
```

sxml prints:

```text
"order 42 paid"
"order 42 shipped"
"order 43 paid"
```

### Values must be strings

```xquery
file:append-text-lines("n.txt", (1 to 3) ! string()), file:read-text("n.txt") eq string-join(1 to 3, file:line-separator()) || file:line-separator()
```

sxml prints:

```text
true()
```

## Where sxml differs from the specification

The specification writes no byte order mark to a non-empty file. sxml writes one on every `UTF-16` append, so the second call adds `FE FF` in the middle of the file (10 octets expected, 12 written). Use `UTF-16BE` or `UTF-16LE` to append without one.

```xquery
file:append-text-lines("log.txt", "a", "UTF-16"), file:append-text-lines("log.txt", "b", "UTF-16"), bin:length(file:read-binary("log.txt"))
```

sxml today prints:

```text
12
```

## Notes

- An empty sequence creates the file, if missing, and adds nothing.
- The separator is `file:line-separator()`: a newline on Linux and macOS, a carriage return and newline on Windows.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:append-text-lines)`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[file:write-text-lines](/reference/file/write-text-lines), [file:append-text](/reference/file/append-text), [file:read-text-lines](/reference/file/read-text-lines), [file:line-separator](/reference/file/line-separator)
