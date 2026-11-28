---
title: file:is-absolute
outline: [2, 3]
---

# file:is-absolute

<span class="ref-badge ref-complete">Complete</span>

Tells whether a path is absolute, that is, names a location without reference to the current directory. It looks at the text only; the file system is not consulted.

- **Specification:** [EXPath File Module 4.0, File Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-is-absolute)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:is-absolute($path as xs:string) as xs:boolean
```

## When to use it

Use it to decide whether a path from a configuration file or a parameter has to be resolved first; `file:resolve-path` does that resolution and gives an absolute path either way.

## Examples

### Relative and absolute paths

```xquery
file:is-absolute("data/orders.xml"), file:is-absolute("./orders.xml"), file:is-absolute("/var/data")
```

sxml prints:

```text
false()
false()
true()
```

### A file URI is absolute

```xquery
file:is-absolute("file:///var/data/orders.xml")
```

sxml prints:

```text
true()
```

## Notes

- The answer depends on the operating system: on Linux and macOS `C:/data` is a relative path, on Windows `/data` is not absolute.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:is-absolute)`): 3 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 1 not run here

## See also

[file:resolve-path](/reference/file/resolve-path), [file:path-to-native](/reference/file/path-to-native), [file:current-dir](/reference/file/current-dir)
