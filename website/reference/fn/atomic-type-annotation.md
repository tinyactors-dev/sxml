---
title: fn:atomic-type-annotation
outline: [2, 3]
---

# fn:atomic-type-annotation

<span class="ref-badge ref-complete">Complete</span>

Returns the schema type of one atomic value as a type record (the same record `schema-type` gives), from which `?name` reads its type name.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions returning type information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-atomic-type-annotation)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:atomic-type-annotation($value as xs:anyAtomicType) as fn:schema-type-record
```

## When to use it

Reach for it when the type itself is the data: to report it, or to test another value against the same type with `?matches`. For a quick look at a value's type, `type-of` is simpler.

## Examples

```xquery
atomic-type-annotation(23)?name, atomic-type-annotation(xs:byte(1))?name
```

sxml prints:

```text
#xs:integer
#xs:byte
```

### Does another value have the same type?

```xquery
let $x := 23, $y := 93.7
return atomic-type-annotation($x)?matches($y)
```

sxml prints:

```text
false()
```

### A node is atomized first

With this document as the context item:

```xml
<qty>5</qty>
```

```xquery
atomic-type-annotation(/qty)?name
```

sxml prints:

```text
#xs:untypedAtomic
```

### Exactly one value

```xquery
atomic-type-annotation((1, 2))
```

raises `err:XPTY0004`.

## Conformance

- **W3C QT4 test suite** (`fn-atomic-type-annotation`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:node-type-annotation](/reference/fn/node-type-annotation), [fn:schema-type](/reference/fn/schema-type), [fn:type-of](/reference/fn/type-of)
