---
title: file:create-temp-file
outline: [2, 3]
---

# file:create-temp-file

<span class="ref-badge ref-complete">Complete</span>

Creates a new, empty file with a unique name and returns its absolute path. The name starts with `$prefix` and ends with `$suffix`; it is made in `$dir`, or in the system's temporary directory.

- **Specification:** [EXPath File Module 4.0, Manipulation of Files and Directories](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-create-temp-file)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:create-temp-file(
  $prefix as xs:string? := (),
  $suffix as xs:string? := (),
  $dir as xs:string? := ()
) as xs:string
```

## When to use it

Use it for intermediate results, or to publish a file safely: write the temporary file in the target's directory, then `file:move` it over the final name. Nothing deletes it automatically.

## Examples

### An empty file with a chosen suffix

```xquery
let $file := file:create-temp-file("export-", ".csv", ".")
return (file:is-file($file), file:size($file), starts-with(file:name($file), "export-"), ends-with($file, ".csv"))
```

sxml prints:

```text
true()
0
true()
true()
```

### Write, then move into place

```xquery
let $draft := file:create-temp-file(dir := ".")
return (file:write-text($draft, "final"), file:move($draft, "report.txt"), file:read-text("report.txt"))
```

sxml prints:

```text
"final"
```

### The directory must exist

```xquery
file:create-temp-file(dir := "missing")
```

raises `err:no-dir`.

## Notes

- Without `$dir` the file goes to `file:temp-dir()`. The part of the name between prefix and suffix is chosen by sxml; do not rely on its form.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:create-temp-file)`): 4 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[file:create-temp-dir](/reference/file/create-temp-dir), [file:temp-dir](/reference/file/temp-dir), [file:move](/reference/file/move), [file:delete](/reference/file/delete)
