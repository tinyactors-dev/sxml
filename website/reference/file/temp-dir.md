---
title: file:temp-dir
outline: [2, 3]
---

# file:temp-dir

<span class="ref-badge ref-complete">Complete</span>

Returns the absolute path of the operating system's directory for temporary files, ending with a separator, such as `/tmp/`.

- **Specification:** [EXPath File Module 4.0, System Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-temp-dir)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:temp-dir() as xs:string
```

## When to use it

Use it as the place for files that need not survive, or pass it on as the `$dir` of `file:create-temp-file` and `file:create-temp-dir`, which use it by default anyway. To avoid name clashes, create files there with those functions instead of fixed names.

## Examples

### An absolute directory path

```xquery
file:is-absolute(file:temp-dir()), ends-with(file:temp-dir(), file:dir-separator())
```

sxml prints:

```text
true()
true()
```

### Where temporary files go

```xquery
let $file := file:create-temp-file("sxml-doc-")
return (file:parent($file) = file:temp-dir(), file:delete($file))
```

sxml prints:

```text
true()
```

## Notes

- On Linux and macOS the `sxml` command line takes the `TMPDIR` environment variable when it holds an absolute path, else `/tmp/`. The value differs between machines, so do not print it in tests.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:temp-dir)`): 1 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[file:create-temp-file](/reference/file/create-temp-file), [file:create-temp-dir](/reference/file/create-temp-dir), [file:current-dir](/reference/file/current-dir), [file:base-dir](/reference/file/base-dir)
