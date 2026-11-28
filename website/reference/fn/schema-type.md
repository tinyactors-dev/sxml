---
title: fn:schema-type
outline: [2, 3]
---

# fn:schema-type

<span class="ref-badge ref-complete">Complete</span>

Looks up a schema type by name, such as `#xs:integer`, and returns a record describing it: its name, variety, base and primitive types, and functions that test or cast a value against it. An unknown name gives the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions returning type information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-schema-type)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:schema-type($name as xs:QName) as fn:schema-type-record?
```

## When to use it

Use it to ask questions about types at run time: whether a type exists in the static context, how types derive from each other, or whether a value is valid for a type named in data, with `?matches` and `?constructor`.

## Examples

### Walking up the type hierarchy

```xquery
schema-type(#xs:positiveInteger)?base-type()?name,
schema-type(#xs:long)?primitive-type()?name
```

sxml prints:

```text
#xs:nonNegativeInteger
#xs:decimal
```

### Testing and casting against a type named at run time

With `$type` bound to:

```xquery
"integer"
```

```xquery
let $t := schema-type(QName("http://www.w3.org/2001/XMLSchema", $type))
return ($t?matches(23), $t?matches("23"), $t?constructor("42"))
```

sxml prints:

```text
true()
false()
42
```

### A union type and its members

```xquery
schema-type(#xs:numeric)?variety, schema-type(#xs:numeric)?members()?name
```

sxml prints:

```text
"union"
#xs:double
#xs:float
#xs:decimal
```

### A type that is not known

```xquery
schema-type(QName("urn:example", "order-type"))
```

sxml prints:

```text

```

## Notes

- `?matches` tests the value as it is, without casting: the string `"23"` does not match `xs:integer`. `?constructor` casts.

## Conformance

- **W3C QT4 test suite** (`fn-schema-type`): 14 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:atomic-type-annotation](/reference/fn/atomic-type-annotation), [fn:node-type-annotation](/reference/fn/node-type-annotation), [fn:type-of](/reference/fn/type-of)
