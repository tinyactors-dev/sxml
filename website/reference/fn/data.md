---
title: fn:data
outline: [2, 3]
---

# fn:data

<span class="ref-badge ref-complete">Complete</span>

Atomizes a sequence: nodes are replaced by their typed values, arrays are flattened into their members' atomic values, and atomic items are kept.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-data)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:data($input as item()* := .) as xs:anyAtomicType*
```

## When to use it

Atomization happens implicitly wherever an atomic value is expected (arithmetic, comparisons, function arguments), so call `data` when you want it explicitly: to pass atomic values on, to flatten an array, or to see the type a node's value has. In an untyped document that type is `xs:untypedAtomic`.

## Examples

### Arrays are flattened

```xquery
data([ [ 1, 2 ], [ 3, 4 ] ])
```

sxml prints:

```text
1
2
3
4
```

### Untyped nodes give xs:untypedAtomic

```xquery
data(<item price="3"/>/@price) instance of xs:untypedAtomic
```

sxml prints:

```text
true()
```

### An element's typed value is its text

```xquery
data(<a><b>1</b><b>2</b></a>)
```

sxml prints:

```text
"12"
```

### Maps and functions cannot be atomized

```xquery
data({ "a": 1 })
```

raises `err:FOTY0013`.

## Notes

- Unlike `string`, `data` takes any number of items and keeps types: a number stays a number.

## Conformance

- **W3C QT4 test suite** (`fn-data`): 70 passed, 0 failed, 0 errors, 3 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:string](/reference/fn/string), [fn:nilled](/reference/fn/nilled), [fn:jvalue](/reference/fn/jvalue)
