---
title: file:exists
outline: [2, 3]
---

# file:exists

<span class="ref-badge ref-complete">Complete</span>

Tells whether anything, a file or a directory, is at a path. It never raises an error: a path that cannot be checked counts as missing.

- **Specification:** [EXPath File Module 4.0, File Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-exists)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:exists($path as xs:string) as xs:boolean
```

## When to use it

Use it to guard a read or to skip work already done. When the kind of entry matters, use `file:is-file` or `file:is-dir`, which also say no for the other kind.

## Examples

### Before and after writing

```xquery
file:exists("cache.txt"), file:write-text("cache.txt", "warm"), file:exists("cache.txt")
```

sxml prints:

```text
false()
true()
```

### Directories count too

```xquery
file:exists("."), file:exists("/")
```

sxml prints:

```text
true()
true()
```

## Notes

- Checking first and then reading is not atomic: another process may remove the file in between. Where that matters, read and catch `file:not-found` instead.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:exists)`): 12 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[file:is-file](/reference/file/is-file), [file:is-dir](/reference/file/is-dir), [file:read-text](/reference/file/read-text), [fn:doc-available](/reference/fn/doc-available)
