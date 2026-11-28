---
title: file:list-roots
outline: [2, 3]
---

# file:list-roots

<span class="ref-badge ref-complete">Complete</span>

Returns the root directories of the file system: a single `/` on Linux and macOS, the drive roots such as `C:\` on Windows.

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-list-roots)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:list-roots() as xs:string*
```

## When to use it

Use it as the starting point of a tool that lets someone browse the whole file system, or to find out which kind of system a query runs on.

## Examples

### On Linux and macOS

```xquery
file:list-roots()
```

sxml prints:

```text
"/"
```

## Notes

- The result depends on the machine, so code meant to run everywhere should not assume a single root.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:list-roots)`): 2 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[file:dir-separator](/reference/file/dir-separator), [file:list](/reference/file/list), [file:is-absolute](/reference/file/is-absolute)
