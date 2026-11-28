---
title: fn:string
outline: [2, 3]
---

# fn:string

<span class="ref-badge ref-complete">Complete</span>

Converts one item to an `xs:string`: a node gives its string value (all its descendant text, concatenated), an atomic item is cast, and the empty sequence gives `""`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-string)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:string($value as item()? := .) as xs:string
```

## When to use it

Use it when you want text regardless of markup, such as the words of a paragraph with inline elements, or in a path step (`//title ! string()`) to get strings instead of nodes. For the typed value of a node, use `data`; to join several items, use `string-join`.

## Examples

### The string value ignores markup

```xquery
string(<p>There <b>lived</b> a hobbit.</p>)
```

sxml prints:

```text
"There lived a hobbit."
```

### Atomic items are cast, the empty sequence is ""

```xquery
string(23), string(1e0), string(false()), string(())
```

sxml prints:

```text
"23"
"1"
"false"
""
```

### One item only

```xquery
string((1, 2))
```

raises `err:XPTY0004`.

### Maps, arrays and functions have no string value

```xquery
string([ "a" ])
```

raises `err:FOTY0014`.

## Notes

- A sequence of nodes needs a step per node: `//item ! string()` gives one string each, while `string(//item)` raises `XPTY0004` as soon as there are two.

## Conformance

- **W3C QT4 test suite** (`fn-string`): 82 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[fn:data](/reference/fn/data), [fn:string-join](/reference/fn/string-join), [fn:normalize-space](/reference/fn/normalize-space), [fn:serialize](/reference/fn/serialize)
