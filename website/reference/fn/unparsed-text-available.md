---
title: fn:unparsed-text-available
outline: [2, 3]
---

# fn:unparsed-text-available

<span class="ref-badge ref-complete">Complete</span>

Tells whether `unparsed-text` would succeed for a URI and encoding: `true` when the resource can be read and decodes to permitted characters, `false` otherwise, without raising an error.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unparsed-text-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:unparsed-text-available(
  $source as xs:string?,
  $options as (xs:string | map(*))? := {}
) as xs:boolean
```

## When to use it

Use it before `unparsed-text` or `unparsed-text-lines` when a missing or undecodable file is a normal case. Pass the same encoding or options you will read with, since the answer depends on them.

## Examples

### Missing, not UTF-8, and readable

```xquery
file:write-binary("latin1.txt", xs:hexBinary("E9")),
unparsed-text-available("missing.txt"),
unparsed-text-available("latin1.txt"),
unparsed-text-available("latin1.txt", { "encoding": "iso-8859-1" })
```

sxml prints:

```text
false()
false()
true()
```

## Notes

- A directory is not a text resource: `unparsed-text-available` is `false` for it.

## Conformance

- **W3C QT4 test suite** (`fn-unparsed-text-available`): 57 passed, 0 failed, 0 errors, 6 not run

## See also

[fn:unparsed-text](/reference/fn/unparsed-text), [fn:unparsed-text-lines](/reference/fn/unparsed-text-lines), [fn:doc-available](/reference/fn/doc-available), [file:exists](/reference/file/exists)
