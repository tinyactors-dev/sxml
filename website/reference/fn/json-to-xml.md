---
title: fn:json-to-xml
outline: [2, 3]
---

# fn:json-to-xml

<span class="ref-badge ref-complete">Complete</span>

Parses a JSON text into XML: one element per JSON value (`map`, `array`, `string`, `number`, `boolean`, `null`) in the `fn` namespace, with object keys in `key` attributes.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JSON Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-json-to-xml)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:json-to-xml($value as xs:string?, $options as map(*)? := {}) as document-node(fn:*)?
```

## When to use it

Choose it over `parse-json` when you want to process JSON with XML tools: template rules in XSLT, path expressions over the whole structure, or a lossless round trip through `xml-to-json`. A key that repeats in an object is kept twice, where `parse-json` keeps one value.

## Examples

### Every JSON value becomes an element

```xquery
json-to-xml('{"id": 7, "tags": ["new"], "note": null, "paid": true}')
```

sxml prints:

```text
<map xmlns="http://www.w3.org/2005/xpath-functions"><number key="id">7</number><array key="tags"><string>new</string></array><null key="note"/><boolean key="paid">true</boolean></map>
```

### Finding values with a path

```xquery
json-to-xml('{"order": {"lines": [{"sku": "A1"}, {"sku": "B2"}]}}')//fn:string[@key = "sku"] ! string()
```

sxml prints:

```text
"A1"
"B2"
```

### Duplicate keys are kept

```xquery
count(json-to-xml('{"a": 1, "a": 2}')/fn:map/fn:number)
```

sxml prints:

```text
2
```

### Not JSON

```xquery
json-to-xml("{")
```

raises `err:FOJS0001`.

## Notes

- The elements are in `http://www.w3.org/2005/xpath-functions`, so paths need the `fn` prefix: `//fn:string`, not `//string`. Numbers stay text in the element; nothing is converted to `xs:double`.
- With `"escape": true()` a string keeps JSON escapes such as `\u0001` and the element gets `escaped="true"`, so `xml-to-json` writes them back unchanged.

## Conformance

- **W3C QT4 test suite** (`fn-json-to-xml`): 97 passed, 1 failed, 0 errors, 6 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

::: details Test suite discrepancies

- `fn-json-to-xml/json-to-xml-045` (XQ40, fail). F&O 4.0 §17.4.6 substitutes the fallback character for codepoints invalid in the supported XML version. U+0001 and U+0008 are valid XML 1.1 character references. The fixture expects XML 1.0 substitution.

:::

## See also

[fn:xml-to-json](/reference/fn/xml-to-json), [fn:parse-json](/reference/fn/parse-json), [fn:json-doc](/reference/fn/json-doc)
