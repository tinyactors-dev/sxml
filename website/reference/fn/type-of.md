---
title: fn:type-of
outline: [2, 3]
---

# fn:type-of

<span class="ref-badge ref-partial">Partial</span>

Describes the type of any value as a sequence-type string, such as `"xs:integer+"` or `"(xs:integer|xs:decimal)+"`, for debugging and messages.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions returning type information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-type-of)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:type-of($value as item()*) as xs:string
```

## When to use it

Use it in trace output and error messages to show what a value actually is. To branch on a type, use `instance of` or a `typeswitch`: the string is one matching type, not necessarily the most specific one.

## Examples

### Atomic values, with an occurrence indicator

```xquery
type-of(1), type-of(1 to 5), type-of((1, 2.5, 3))
```

sxml prints:

```text
"xs:integer"
"xs:integer+"
"(xs:integer|xs:decimal)+"
```

### Nodes are described by their kind

With this document as the context item:

```xml
<order id="7">3 items<item/></order>
```

```xquery
type-of(/order), type-of(/order/@id), type-of(/order/node())
```

sxml prints:

```text
"element()"
"attribute()"
"(text()|element())+"
```

### Maps, arrays, functions and nothing

```xquery
type-of({ "a": 1 }), type-of([1, 2]), type-of(upper-case#1), type-of(())
```

sxml prints:

```text
"map(*)"
"array(*)"
"fn(*)"
"empty-sequence()"
```

## Where sxml differs from the specification

F&O 4.0 names the record type of a value that one of its functions returns: `"Q{http://www.w3.org/2005/xpath-functions}uri-structure-record"` here. sxml gives `"map(*)"`.

```xquery
type-of(parse-uri("http://example.com/"))
```

sxml today prints:

```text
"map(*)"
```

## Notes

- A node's type annotation is not shown: an element is `"element()"` whether it was validated or not. Use `node-type-annotation` for that.

## Conformance

- **W3C QT4 test suite** (`fn-type-of`): 35 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 13 passed, 1 failed, 0 not run here

::: details The specification's examples that fail
```xquery
type-of(parse-uri('http://example.com/'))
```

The specification expects:

```text
"Q{http://www.w3.org/2005/xpath-functions}uri-structure-record"
```

sxml gives:

```text
FAIL "map(*)" <> "Q{http://www.w3.org/2005/xpath-functions}uri-structure-record"
```

:::

## See also

[fn:atomic-type-annotation](/reference/fn/atomic-type-annotation), [fn:node-type-annotation](/reference/fn/node-type-annotation), [fn:schema-type](/reference/fn/schema-type), [fn:trace](/reference/fn/trace)
