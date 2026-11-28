---
title: file:last-modified
outline: [2, 3]
---

# file:last-modified

<span class="ref-badge ref-complete">Complete</span>

Returns when a file or directory was last changed, as an `xs:dateTime` with a timezone, so it compares directly with other dates and times.

- **Specification:** [EXPath File Module 4.0, File Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-last-modified)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:last-modified($path as xs:string) as xs:dateTime
```

## When to use it

Use it for "newer than" decisions: rebuild an output only when its source changed after it, or pick the files touched in the last hour.

## Examples

### A file just written is recent

```xquery
file:write-text("feed.xml", "<feed/>"),
current-dateTime() - file:last-modified("feed.xml") lt xs:dayTimeDuration("PT1M")
```

sxml prints:

```text
true()
```

### Directories have one too

```xquery
file:create-dir("cache"), file:last-modified("cache") instance of xs:dateTime
```

sxml prints:

```text
true()
```

### A missing path is an error

```xquery
file:last-modified("missing.xml")
```

raises `err:not-found`.

## Notes

- The value comes from the file system, so its precision and its meaning for a directory (usually the last time an entry was added or removed) depend on it.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:last-modified)`): 3 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[file:size](/reference/file/size), [file:exists](/reference/file/exists), [file:descendants](/reference/file/descendants)
