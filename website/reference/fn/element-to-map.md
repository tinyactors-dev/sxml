---
title: fn:element-to-map
outline: [2, 3]
---

# fn:element-to-map

<span class="ref-badge ref-complete">Complete</span>

Converts an element and everything below it into a map shaped for JSON output: the element's name is the one key, attributes become `@name` entries, repeated children become arrays and mixed content an array of strings and maps.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Converting elements to maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-element-to-map)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:element-to-map(
  $element as (document-node(*) | element())?,
  $options as map(*)? := {}
) as map(xs:string, item()?)?
```

## When to use it

Use it to turn XML into JSON without writing the conversion by hand: `serialize(element-to-map($doc), { "method": "json" })`. Each element's layout is chosen from that element alone; when documents of one kind must all convert the same way (a list of one item still an array), pass a plan from `fn:element-to-map-plan` as the `plan` option.

## Examples

### Attributes, a record, a list

```xquery
element-to-map(<order id="A1"><line sku="P1"/><line sku="P2"/></order>)
```

sxml prints:

```text
{"order":{"@id":"A1","line":[{"@sku":"P1"},{"@sku":"P2"}]}}
```

### Text content and the content key

```xquery
element-to-map(<price currency="USD">12.16</price>),
element-to-map(<price currency="USD">12.16</price>,
  { "attribute-marker": "", "content-key": "value" })
```

sxml prints:

```text
{"price":{"@currency":"USD","#content":12.16}}
{"price":{"currency":"USD","value":12.16}}
```

### Mixed content

```xquery
element-to-map(<p>Hello <b>world</b>!</p>)
```

sxml prints:

```text
{"p":["Hello ",{"b":"world"},"!"]}
```

### A plan that prescribes a type

```xquery
element-to-map(<a>haha</a>, { "plan": { "a": { "layout": "simple", "type": "boolean" } } })
```

raises `err:FOJS0010`.

## Notes

- Without a plan, the shape depends on the data: `<a><b>1</b></a>` gives `{ "a": { "b": 1 } }` but `<a><b>1</b><b>2</b></a>` gives `{ "a": [ 1, 2 ] }`. Consumers that expect one shape need a plan.
- Element content that looks like a number becomes a number (`12.16` above); other text stays `xs:untypedAtomic`. The `liberal` option keeps content a plan's type cannot be cast to instead of raising `FOJS0010`.
- `name-format` (`default`, `local`, `eqname`, `lexical`) chooses how namespaced names appear in the keys; `escape-names` decodes `_xHHHH_` escapes such as `first_x0020_name`.

## Conformance

- **W3C QT4 test suite** (`fn-element-to-map`): 220 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here
- **Declared type:** parameter $element: the specification declares (document-node(*) | element())?, sxml node()?

## See also

[fn:element-to-map-plan](/reference/fn/element-to-map-plan), [fn:map-to-element](/reference/fn/map-to-element), [fn:xml-to-json](/reference/fn/xml-to-json), [fn:serialize](/reference/fn/serialize)
