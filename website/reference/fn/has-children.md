---
title: fn:has-children
outline: [2, 3]
---

# fn:has-children

<span class="ref-badge ref-complete">Complete</span>

Returns `true` if a node has at least one child node of any kind (element, text, comment or processing instruction); attributes do not count. A JNode for a map or array has children when it has entries.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-has-children)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:has-children($node as node()? := .) as xs:boolean
```

## When to use it

It means the same as `exists($node/node())`, and is written this way so that a streaming XSLT stylesheet can test for children without a second downward selection. Outside streaming, either form will do.

## Examples

```xquery
has-children(<p>One</p>), has-children(<p/>), has-children(<p id="x"/>)
```

sxml prints:

```text
true()
false()
false()
```

### The empty sequence gives false

```xquery
has-children(())
```

sxml prints:

```text
false()
```

### Arrays wrapped in a JNode

```xquery
has-children(jtree([ 1, 2 ])), has-children(jtree([]))
```

sxml prints:

```text
true()
false()
```

## Conformance

- **W3C QT4 test suite** (`fn-has-children`): 46 passed, 0 failed, 0 errors, 2 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here

## See also

[fn:exists](/reference/fn/exists), [fn:empty](/reference/fn/empty), [fn:jtree](/reference/fn/jtree)
