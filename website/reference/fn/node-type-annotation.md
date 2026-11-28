---
title: fn:node-type-annotation
outline: [2, 3]
---

# fn:node-type-annotation

<span class="ref-badge ref-complete">Complete</span>

Returns the type annotation of an element or attribute as a type record: `xs:untyped` and `xs:untypedAtomic` for nodes that were not validated, the schema's type for nodes that were.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions returning type information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-node-type-annotation)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:node-type-annotation($node as (element() | attribute())) as fn:schema-type-record
```

## When to use it

Use it to find out whether, and against which type, a node was validated, for example after `json-to-xml` with validation or a document read with a schema.

## Examples

### Unvalidated nodes

With this document as the context item:

```xml
<order id="7"/>
```

```xquery
node-type-annotation(/order)?name, node-type-annotation(/order/@id)?name
```

sxml prints:

```text
#xs:untyped
#xs:untypedAtomic
```

### Validated nodes carry the schema's types

```xquery
let $x := json-to-xml("[23, 24]", { "validate": true() })
let $type := node-type-annotation($x//fn:number[1])
return ($type?name, $type?base-type()?name)
```

sxml prints:

```text
#fn:numberType
#fn:finiteNumberType
```

### Only elements and attributes have annotations

With this document as the context item:

```xml
<order id="7">text</order>
```

```xquery
node-type-annotation(/order/text())
```

raises `err:XPTY0004`.

## Conformance

- **W3C QT4 test suite** (`fn-node-type-annotation`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 2 not run here
- **Declared type:** parameter $node: the specification declares (element() | attribute()), sxml xnode()

## See also

[fn:atomic-type-annotation](/reference/fn/atomic-type-annotation), [fn:schema-type](/reference/fn/schema-type), [fn:type-of](/reference/fn/type-of)
