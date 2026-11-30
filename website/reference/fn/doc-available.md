---
title: fn:doc-available
outline: [2, 3]
---

# fn:doc-available

<span class="ref-badge ref-complete">Complete</span>

Tells whether `doc` would succeed for a URI: `true` when the resource can be read and parses as a well-formed XML document, `false` otherwise, without raising an error.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-doc-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:doc-available($source as xs:string?, $options as map(*)? := {}) as xs:boolean
```

## When to use it

Use it to make an optional input optional: `if (doc-available($uri)) then doc($uri) else $defaults`.

## Examples

### A missing file and one that is not well-formed

```xquery
file:write-text("broken.xml", "<order>"),
file:write("order.xml", <order/>),
doc-available("missing.xml"), doc-available("broken.xml"), doc-available("order.xml")
```

sxml prints:

```text
false()
false()
true()
```

### A fallback for an optional file

```xquery
let $uri := "settings.xml"
return if (doc-available($uri)) then doc($uri)/settings/@lang/string() else "en"
```

sxml prints:

```text
"en"
```

## Notes

- `doc-available(())` is `false`, while `doc(())` is the empty sequence.
- An invalid `xsd-validation` option raises `XPTY0004`. With the default `stable` option, a failed probe stays unavailable to later calls with the same URI, options and context in that evaluation.

## Conformance

- **W3C QT4 test suite** (`fn-doc-available`): 44 passed, 0 failed, 0 errors, 3 not run

## See also

[fn:doc](/reference/fn/doc), [fn:unparsed-text-available](/reference/fn/unparsed-text-available)
