---
title: file:create-temp-dir
outline: [2, 3]
---

# file:create-temp-dir

<span class="ref-badge ref-complete">Complete</span>

Creates a new, empty directory with a unique name and returns its absolute path, ending with a separator. The name starts with `$prefix` and ends with `$suffix`; it is made in `$dir`, or in the system's temporary directory.

- **Specification:** [EXPath File Module 4.0, Manipulation of Files and Directories](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-create-temp-dir)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:create-temp-dir(
  $prefix as xs:string? := (),
  $suffix as xs:string? := (),
  $dir as xs:string? := ()
) as xs:string
```

## When to use it

Use it for scratch space that must not collide with another run, such as unpacking an archive or staging output before moving it into place. Delete it yourself when done: nothing removes it automatically.

## Examples

### A fresh directory, here

```xquery
let $work := file:create-temp-dir("build-", dir := ".")
return (file:is-dir($work), starts-with(file:name($work), "build-"), empty(file:list($work)))
```

sxml prints:

```text
true()
true()
true()
```

### Every call gives a new one

```xquery
file:create-temp-dir(dir := ".") ne file:create-temp-dir(dir := ".")
```

sxml prints:

```text
true()
```

### Use it, then clean up

```xquery
let $work := file:create-temp-dir(dir := ".")
return (file:write-text($work || "part.txt", "x"), file:size($work, true()), file:delete($work, true()), file:exists($work))
```

sxml prints:

```text
1
false()
```

### The parent must exist

```xquery
file:create-temp-dir(dir := "missing")
```

raises `err:no-dir`.

## Notes

- The part of the name between prefix and suffix is chosen by sxml and differs from run to run; do not rely on its form.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:create-temp-dir)`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 2 not run here

## See also

[file:create-temp-file](/reference/file/create-temp-file), [file:temp-dir](/reference/file/temp-dir), [file:delete](/reference/file/delete), [file:create-dir](/reference/file/create-dir)
