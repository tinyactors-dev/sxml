---
title: fn:static-base-uri
outline: [2, 3]
---

# fn:static-base-uri

<span class="ref-badge ref-complete">Complete</span>

Returns the base URI of the query or stylesheet itself, against which relative URIs in `doc`, `resolve-uri` and `unparsed-text` are resolved.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing the context](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-static-base-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:static-base-uri() as xs:anyURI?
```

## When to use it

Use it to find files that live next to the query, or in a message that says which module failed. The `sxml` program sets it to the query file, or to the working directory for an `--expression`; an XQuery prolog can set it with `declare base-uri`.

## Examples

### Set by the prolog

```xquery
declare base-uri "http://example.com/orders/";
static-base-uri(), resolve-uri("42.xml")
```

sxml prints:

```text
"http://example.com/orders/"
"http://example.com/orders/42.xml"
```

### resolve-uri with one argument uses it

```xquery
resolve-uri("data/input.xml") eq resolve-uri("data/input.xml", static-base-uri())
```

sxml prints:

```text
true()
```

## Notes

- It is not the base URI of the document being processed: for that, use `base-uri(/)`.

## Conformance

- **W3C QT4 test suite** (`fn-static-base-uri`): 18 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:resolve-uri](/reference/fn/resolve-uri), [fn:base-uri](/reference/fn/base-uri), [fn:doc](/reference/fn/doc)
