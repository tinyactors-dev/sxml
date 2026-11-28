---
title: fn:nilled
outline: [2, 3]
---

# fn:nilled

<span class="ref-badge ref-complete">Complete</span>

Tells whether an element has been marked nil by schema validation: `true` for a nillable element carrying `xsi:nil="true"`, `false` for any other element, and the empty sequence for other nodes.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-nilled)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:nilled($node as xnode()? := .) as xs:boolean?
```

## When to use it

Only meaningful for schema-validated input, where it separates an element that is explicitly nil from one that is merely empty. In an untyped document, test the attribute itself: `@xsi:nil = ("true", "1")`.

## Examples

### Untyped elements are never nilled

```xquery
nilled(<price xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:nil="true"/>)
```

sxml prints:

```text
false()
```

### Only elements have the property

```xquery
nilled(attribute id { 1 }), nilled(text { "x" })
```

sxml prints:

```text

```

```xquery
nilled("price")
```

raises `err:XPTY0004`.

## Conformance

- **W3C QT4 test suite** (`fn-nilled`): 64 passed, 0 failed, 0 errors, 1 not run

## See also

[fn:data](/reference/fn/data), [fn:has-children](/reference/fn/has-children)
