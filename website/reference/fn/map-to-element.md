---
title: fn:map-to-element
outline: [2, 3]
---

# fn:map-to-element

<span class="ref-badge ref-complete">Complete</span>

Builds an element from a single-entry map in the shape `fn:element-to-map` produces: the key is the element name, `@name` entries become attributes, nested maps child elements, arrays repeated children or mixed content.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Converting elements to maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-to-element)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:map-to-element($map as map(*)?, $options as map(*)? := {}) as element()?
```

## When to use it

Use it to turn JSON (after `parse-json`) back into XML, or to undo `fn:element-to-map`. Pass the same options, and the same plan, that the conversion to a map used: a list layout keeps no child names, so without a plan saying the child name it cannot be rebuilt.

## Examples

### Attributes and content

```xquery
map-to-element({ "price": { "@currency": "USD", "#content": 12.16 } })
```

sxml prints:

```text
<price currency="USD">12.16</price>
```

### From parsed JSON

```xquery
map-to-element(parse-json('{ "order": { "@id": "A1", "line": [ { "@sku": "P1" }, { "@sku": "P2" } ] } }'))
```

sxml prints:

```text
<order id="A1"><line sku="P1"/><line sku="P2"/></order>
```

### A list needs its child name from a plan

```xquery
map-to-element({ "list": [ 1, 2 ] },
  { "plan": { "list": { "layout": "list", "child": "item" } } })
```

sxml prints:

```text
<list><item>1</item><item>2</item></list>
```

### Not the shape element-to-map makes

```xquery
map-to-element({ "a": 1, "b": 2 })
```

raises `err:FOJS0009`.

## Notes

- A key that is not an XML name, such as `"first name"`, raises `FOJS0009`; with `{ "escape-names": true() }` it is written as `first_x0020_name` instead.

## Conformance

- **W3C QT4 test suite** (`fn-map-to-element`): 233 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

::: details Test suite discrepancies

- `fn-map-to-element/map-to-element-014` (XP40, fail). The expected string assumes XQuery entity expansion in the XPath literal. XPath retains the literal ampersand sequence.
- `fn-map-to-element/map-to-element-021` (XP40, fail). The expected string assumes XQuery entity expansion in the XPath literal. XPath retains the literal ampersand sequence.

:::

## See also

[fn:element-to-map](/reference/fn/element-to-map), [fn:element-to-map-plan](/reference/fn/element-to-map-plan), [fn:json-to-xml](/reference/fn/json-to-xml), [fn:parse-json](/reference/fn/parse-json)
