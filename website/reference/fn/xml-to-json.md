---
title: fn:xml-to-json
outline: [2, 3]
---

# fn:xml-to-json

<span class="ref-badge ref-complete">Complete</span>

Writes the XML representation of JSON (the `fn:map`, `fn:array`, `fn:string`, `fn:number`, `fn:boolean` and `fn:null` elements that `json-to-xml` produces) as a JSON string.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JSON Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-xml-to-json)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:xml-to-json($node as xnode()?, $options as map(*)? := {}) as xs:string?
```

## When to use it

Use it at the end of an XML pipeline that builds JSON: transform `json-to-xml` output with templates, or construct the elements directly, then serialize. When you build maps and arrays instead, use `serialize($value, { "method": "json" })`.

## Examples

### Elements to JSON

```xquery
xml-to-json(<map xmlns="http://www.w3.org/2005/xpath-functions">
  <string key="name">Ann</string><number key="age">40</number>
</map>)
```

sxml prints:

```text
"{""name"":""Ann"",""age"":40}"
```

### A round trip

```xquery
xml-to-json(json-to-xml('{"id": 7, "tags": ["new"], "note": null}'))
```

sxml prints:

```text
"{""id"":7,""tags"":[""new""],""note"":null}"
```

### The slash is escaped unless you say otherwise

```xquery
xml-to-json(<string xmlns="http://www.w3.org/2005/xpath-functions">a/b</string>),
xml-to-json(<string xmlns="http://www.w3.org/2005/xpath-functions">a/b</string>, { "escape-solidus": false() })
```

sxml prints:

```text
"""a\/b"""
"""a/b"""
```

### Elements in no namespace are not JSON

```xquery
xml-to-json(<map><string key="name">Ann</string></map>)
```

raises `err:FOJS0006`.

## Notes

- The input must follow the schema exactly: the `fn` namespace, a `key` on each member of a map, a valid number in `fn:number`, no key twice in one map. Anything else raises `FOJS0006`, except an invalid escape sequence in a string marked `escaped="true"`, which raises `FOJS0007`. `"indent": true()` writes one member per line.

## Conformance

- **W3C QT4 test suite** (`fn-xml-to-json`): 163 passed, 1 failed, 0 errors, 6 not run
- **Declared type:** parameter $node: the specification declares xnode()?, sxml node()?

::: details Test suite discrepancies

- `fn-xml-to-json/xml-to-json-065` (XQ40, fail). The XML representation of JSON in F&O 4.0 §17.4.2 defines escaped on string elements. The legacy fixture puts it on a map and expects acceptance.

:::

## See also

[fn:json-to-xml](/reference/fn/json-to-xml), [fn:serialize](/reference/fn/serialize), [fn:parse-json](/reference/fn/parse-json)
