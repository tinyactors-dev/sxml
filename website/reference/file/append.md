---
title: file:append
outline: [2, 3]
---

# file:append

<span class="ref-badge ref-complete">Complete</span>

Serializes a value, as `fn:serialize` would, and adds the result to the end of a file, creating the file if it is missing. The options are the serialization parameters, with the XML method by default.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-append)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:append(
  $file as xs:string,
  $value as item()*,
  $options as (element(output:serialization-parameters) | map(*))? := {}
) as empty-sequence()
```

## When to use it

Use it to grow a file of XML fragments or JSON lines one record at a time. For plain strings use `file:append-text`, which writes them unchanged.

## Examples

### Collecting fragments

```xquery
file:append("events.xml", <event id="1"/>), file:append("events.xml", <event id="2"/>),
file:read-text("events.xml")
```

sxml prints:

```text
"<event id=""1""/><event id=""2""/>"
```

### JSON lines

```xquery
for $order in ({ "id": 1 }, { "id": 2 })
return (file:append("orders.jsonl", $order, { "method": "json" }), file:append-text("orders.jsonl", "&#10;")),
file:read-text-lines("orders.jsonl")
```

sxml prints:

```text
"{""id"":1}"
"{""id"":2}"
```

### Strings are escaped unless the method is text

```xquery
file:append("log.txt", "a < b"), file:append("log.txt", " | a < b", { "method": "text" }),
file:read-text("log.txt")
```

sxml prints:

```text
"a &lt; b | a < b"
```

## Where sxml differs from the specification

The specification writes no byte order mark to a non-empty file, whatever the `byte-order-mark` parameter says. sxml writes one on every call that asks for it, so the second record starts with `EF BB BF` (11 octets expected, 14 written).

```xquery
file:append("log.xml", <a/>, { "byte-order-mark": true() }), file:append("log.xml", <b/>, { "byte-order-mark": true() }), bin:length(file:read-binary("log.xml"))
```

sxml today prints:

```text
14
```

## Notes

- Each call serializes its value on its own and adds no separator, so write line ends or other separators between records yourself.
- The file is created but its directory is not: a missing parent directory raises `file:no-dir`.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:append)`): 4 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 3 not run here
- **Declared type:** parameter $options: the specification declares (element(output:serialization-parameters) | map(*))?, sxml item()?

## See also

[file:append-text](/reference/file/append-text), [file:write](/reference/file/write), [fn:serialize](/reference/fn/serialize)
