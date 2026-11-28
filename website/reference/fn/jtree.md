---
title: fn:jtree
outline: [2, 3]
---

# fn:jtree

<span class="ref-badge ref-complete">Complete</span>

Wraps a value, usually a map or an array such as parsed JSON, in a root JNode, so that path expressions can walk it: `//name` finds entries at any depth, and `..` goes back to the map that holds them.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JNodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-jtree)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:jtree($input as item()*) as jnode(())
```

## When to use it

Use it when the lookup operator `?` is not enough: to search at any depth, to climb back up, or to learn where a value was found (`jkey`, `path`). A path step on a map or array (`$order/items`) wraps it implicitly, so the explicit call is mostly for clarity, or to pass a JNode to a function such as `has-children`.

## Examples

### Find at any depth, then climb back

With `$order` bound to:

```xquery
{ "customer": { "name": "Ada" }, "items": [ { "name": "pen", "qty": 2 } ] }
```

```xquery
jtree($order)//name[. = "pen"]/../qty => jvalue()
```

sxml prints:

```text
2
```

### Where each value was found

With `$order` bound to:

```xquery
{ "customer": { "name": "Ada" }, "items": [ { "name": "pen", "qty": 2 } ] }
```

```xquery
jtree($order)//name ! path(.)
```

sxml prints:

```text
"/customer/name"
"/items/1/name"
```

### The root has no key, and holds the value

```xquery
let $root := jtree([ 1, 2 ]) return (jkey($root), jvalue($root))
```

sxml prints:

```text
[1,2]
```

## Notes

- A step returns JNodes, not values: unwrap them with `jvalue` before handing them to code that expects maps, arrays or strings, and remember that `if ($array/*[1])` tests that the member exists, not that it is true.
- Two calls on the same map are not guaranteed to give the same JNode, so do not rely on `is` or `|` across separate calls.

## Conformance

- **W3C QT4 test suite** (`fn-jtree`): 30 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:jkey](/reference/fn/jkey), [fn:jvalue](/reference/fn/jvalue), [fn:path](/reference/fn/path), [fn:root](/reference/fn/root), [fn:json-doc](/reference/fn/json-doc)
