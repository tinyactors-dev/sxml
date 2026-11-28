---
title: file:dir-separator
outline: [2, 3]
---

# file:dir-separator

<span class="ref-badge ref-complete">Complete</span>

Returns the character that separates the segments of a path on this operating system: `/` on Linux and macOS, `\` on Windows.

- **Specification:** [EXPath File Module 4.0, System Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-dir-separator)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:dir-separator() as xs:string
```

## When to use it

Use it to build or take apart paths in code meant to run everywhere, or to recognize the directories in a listing, whose paths end with it.

## Examples

### On Linux and macOS

```xquery
file:dir-separator()
```

sxml prints:

```text
"/"
```

### Directories in a listing

```xquery
file:create-dir("in/sub"), file:write-text("in/a.txt", ""),
file:list("in")[ends-with(., file:dir-separator())]
```

sxml prints:

```text
"sub/"
```

## Notes

- To join a directory and a name, `file:resolve-path($name, $dir)` needs no separator at all.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:dir-separator)`): 1 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[file:path-separator](/reference/file/path-separator), [file:line-separator](/reference/file/line-separator), [file:resolve-path](/reference/file/resolve-path), [file:list](/reference/file/list)
