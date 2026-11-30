---
title: fn:doc
outline: [2, 3]
---

# fn:doc

<span class="ref-badge ref-complete">Complete</span>

Reads and parses the XML document at a URI and returns its document node. A relative URI is resolved against the base URI: with `sxml xquery` that is the working directory, with `sxml transform` the stylesheet's location.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-doc)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:doc($source as xs:string?, $options as map(*)? := {}) as document-node()?
```

## When to use it

The usual way to bring a second input into a query: a lookup table, a configuration file, the previous version of a document. Guard with `doc-available` when a missing or broken file is a normal case, not an error. For text, JSON or CSV files use `unparsed-text`, `json-doc` or `csv-doc`.

## Examples

### Reading a file the query wrote

```xquery
file:write("order.xml", <order><item price="3"/><item price="4"/></order>),
sum(doc("order.xml")//@price)
```

sxml prints:

```text
7.0e0
```

### The same URI gives the same node

```xquery
file:write("order.xml", <order/>),
doc("order.xml") is doc("order.xml")
```

sxml prints:

```text
true()
```

### Whitespace-only text nodes kept or stripped

```xquery
file:write-text("order.xml", "<order>&#10;  <item/>&#10;</order>"),
count(doc("order.xml")/order/node()),
count(doc("order.xml", { "strip-space": "all" })/order/node())
```

sxml prints:

```text
3
1
```

### A file that is not there

```xquery
doc("missing.xml")
```

raises `err:FODC0002`.

## Notes

- `doc(())` is the empty sequence. A file that exists but is not well-formed raises `FODC0002` too; `doc-available` returns `false` for both.
- Within one evaluation, calls with the same URI, options and context return the same document node by default, including after XInclude, XSD validation or whitespace stripping. Set the `stable` option to `false()` to allow a fresh node. Without validation, document values are untyped, so `sum` gives an `xs:double`.

## Conformance

- **W3C QT4 test suite** (`fn-doc`): 72 passed, 0 failed, 0 errors, 2 wrong error codes, 1 not run

## See also

[fn:doc-available](/reference/fn/doc-available), [fn:collection](/reference/fn/collection), [fn:parse-xml](/reference/fn/parse-xml), [fn:document](/reference/fn/document), [fn:unparsed-text](/reference/fn/unparsed-text), [fn:json-doc](/reference/fn/json-doc)
