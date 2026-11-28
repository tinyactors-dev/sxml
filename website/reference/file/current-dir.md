---
title: file:current-dir
outline: [2, 3]
---

# file:current-dir

<span class="ref-badge ref-complete">Complete</span>

Returns the absolute path of the current working directory, ending with a separator. Every relative path given to a `file:` function is resolved against it.

- **Specification:** [EXPath File Module 4.0, System Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-current-dir)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:current-dir() as xs:string
```

## When to use it

Use it to turn a relative path into an absolute one for output or for another program; `file:resolve-path` does that in one call. For files that belong with the query, use `file:base-dir` instead, which does not change with the directory the query is run from.

## Examples

### Relative paths start here

```xquery
file:resolve-path(".") = file:current-dir(), file:parent("report.csv") = file:current-dir()
```

sxml prints:

```text
true()
true()
```

### An absolute directory path

```xquery
file:is-absolute(file:current-dir()), ends-with(file:current-dir(), file:dir-separator())
```

sxml prints:

```text
true()
true()
```

## Notes

- The value depends on how the program was started, so do not print it in tests or compare it with a fixed string.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:current-dir)`): 1 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[file:base-dir](/reference/file/base-dir), [file:resolve-path](/reference/file/resolve-path), [file:temp-dir](/reference/file/temp-dir), [file:parent](/reference/file/parent)
