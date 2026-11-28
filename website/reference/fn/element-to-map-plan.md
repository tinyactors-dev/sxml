---
title: fn:element-to-map-plan
outline: [2, 3]
---

# fn:element-to-map-plan

<span class="ref-badge ref-complete">Complete</span>

Looks at sample documents or elements and returns a conversion plan for `fn:element-to-map`: for each element name its layout (and the list's child, the simple content's type), and for each attribute name its type.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Converting elements to maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-element-to-map-plan)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:element-to-map-plan($input as (document-node() | element())*) as map( xs:string, ( fn:element-conversion-plan-record | fn:attribute-conversion-plan-record ) )
```

## When to use it

Without a plan, `fn:element-to-map` decides each element's layout from that element alone, so a list with one item comes out as a record. Build a plan from representative samples once, adjust or store it as JSON, and pass it as the `plan` option so that every document of the kind converts to the same shape.

## Examples

### A list and its typed items

```xquery
element-to-map-plan(<a><b>3</b><b>4</b></a>)
```

sxml prints:

```text
{"a":{"layout":"list","child":"b","type":()},"b":{"layout":"simple","child":(),"type":"integer"}}
```

### Attributes are planned under their @name

```xquery
element-to-map-plan((<a x="2">red</a>, <a x="3">blue</a>))
```

sxml prints:

```text
{"a":{"layout":"simple-plus","child":(),"type":()},"@x":{"type":"integer"}}
```

### The plan keeps a one-item list an array

```xquery
element-to-map(<a><b>1</b></a>),
element-to-map(<a><b>1</b></a>,
  { "plan": element-to-map-plan(<a><b>1</b><b>2</b></a>) })
```

sxml prints:

```text
{"a":{"b":1}}
{"a":[1]}
```

## Notes

- The plan is only as good as the samples: samples of different structure give a looser layout (`sequence` or `mixed`), and a document whose element does not fit its planned layout (a list of `b` that holds a `z`) makes `fn:element-to-map` raise `FOJS0008`.

## Conformance

- **W3C QT4 test suite** (`fn-element-to-map-plan`): 21 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
- **Declared type:** parameter $input: the specification declares (document-node() | element())*, sxml node()*
- **Declared type:** result: the specification declares map( xs:string, ( fn:element-conversion-plan-record | fn:attribute-conversion-plan-record ) ), sxml map(xs:string, map(*))

## See also

[fn:element-to-map](/reference/fn/element-to-map), [fn:map-to-element](/reference/fn/map-to-element)
