---
title: file:path-separator
outline: [2, 3]
---

# file:path-separator

<span class="ref-badge ref-complete">Complete</span>

Returns the character that separates the entries of a list of paths, as in the `PATH` environment variable: `:` on Linux and macOS, `;` on Windows.

- **Specification:** [EXPath File Module 4.0, System Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-path-separator)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:path-separator() as xs:string
```

## When to use it

Use it to split or build such a list, for example a search path passed to the query as a string parameter.

## Examples

### On Linux and macOS

```xquery
file:path-separator()
```

sxml prints:

```text
":"
```

### Splitting a search path

```xquery
tokenize("/usr/local/share/xml:/usr/share/xml", file:path-separator())
```

sxml prints:

```text
"/usr/local/share/xml"
"/usr/share/xml"
```

## Notes

- It is not the separator inside one path; that is `file:dir-separator`.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:path-separator)`): 1 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[file:dir-separator](/reference/file/dir-separator), [file:line-separator](/reference/file/line-separator), [fn:tokenize](/reference/fn/tokenize)
