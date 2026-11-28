---
title: file:path-to-uri
outline: [2, 3]
---

# file:path-to-uri

<span class="ref-badge ref-complete">Complete</span>

Turns a file system path into a `file:` URI, as an `xs:anyURI`. A relative path is resolved against the current directory, and characters such as spaces are percent-encoded. The path need not exist.

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-path-to-uri)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:path-to-uri($path as xs:string) as xs:anyURI
```

## When to use it

Use it where a URI is expected rather than a path: `fn:doc`, `fn:unparsed-text`, `fn:collection`, or a link written into an output document.

## Examples

### An absolute path

```xquery
file:path-to-uri("/srv/shop/orders.xml")
```

sxml prints:

```text
"file:///srv/shop/orders.xml"
```

### Spaces are encoded

```xquery
file:path-to-uri("/srv/my orders/2026.xml")
```

sxml prints:

```text
"file:///srv/my%20orders/2026.xml"
```

### Reading a written file with fn:doc

```xquery
file:write("order.xml", <order id="7"/>), doc(file:path-to-uri("order.xml"))/order/@id/string()
```

sxml prints:

```text
"7"
```

## Notes

- The result is not checked against the file system: a URI is returned for any path.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:path-to-uri)`): 2 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 1 not run here

## See also

[file:path-to-native](/reference/file/path-to-native), [file:resolve-path](/reference/file/resolve-path), [fn:doc](/reference/fn/doc), [fn:resolve-uri](/reference/fn/resolve-uri)
