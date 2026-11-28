---
title: file:read-text-lines
outline: [2, 3]
---

# file:read-text-lines

<span class="ref-badge ref-complete">Complete</span>

Reads a file as a sequence of strings, one per line, without the line ends. LF, CR and CRLF all end a line, and a final line end adds no empty string.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-read-text-lines)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:read-text-lines($file as xs:string, $options as (xs:string | map(*))? := ()) as xs:string*
```

## When to use it

Use it for line-oriented files: logs, lists of identifiers, simple CSV. It decodes like `file:read-text` and takes the same encoding name or options (`encoding`, `fallback`).

## Examples

### Every kind of line end

```xquery
file:write-text("mixed.txt", "one&#13;&#10;two&#13;three&#10;"), file:read-text-lines("mixed.txt")
```

sxml prints:

```text
"one"
"two"
"three"
```

### Empty lines are kept

```xquery
file:write-text("gap.txt", "a&#10;&#10;b"), file:read-text-lines("gap.txt")
```

sxml prints:

```text
"a"
""
"b"
```

### Filtering a log

```xquery
file:write-text-lines("app.log", ("INFO start", "ERROR disk full", "INFO stop")),
file:read-text-lines("app.log")[starts-with(., "ERROR")]
```

sxml prints:

```text
"ERROR disk full"
```

## Notes

- An empty file gives the empty sequence. A missing file raises `file:not-found`.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:read-text-lines)`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[file:read-text](/reference/file/read-text), [file:write-text-lines](/reference/file/write-text-lines), [file:append-text-lines](/reference/file/append-text-lines), [fn:unparsed-text-lines](/reference/fn/unparsed-text-lines)
