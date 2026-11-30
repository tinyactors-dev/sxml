---
title: fn:serialize
outline: [2, 3]
---

# fn:serialize

<span class="ref-badge ref-complete">Complete</span>

Turns a value into a string, the way a query's output would be written: XML markup by default, or JSON, HTML, text, CSV or the adaptive form, chosen with serialization parameters in a map.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on XML Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-serialize)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:serialize(
  $input as item()*,
  $options as (element(output:serialization-parameters) | map(*))? := {}
) as xs:string
```

## When to use it

Use it to embed markup as text (an XML payload inside a JSON field, a snippet in a log message) or to produce JSON from maps and arrays with `{ "method": "json" }`. `parse-xml` and `parse-json` read such text back into nodes and maps.

## Examples

### An element as XML text

```xquery
serialize(<order id="7"><item>pen</item></order>)
```

sxml prints:

```text
"<order id=""7""><item>pen</item></order>"
```

### Maps and arrays as JSON

```xquery
serialize({ "id": 7, "items": [1, 2], "paid": true() }, { "method": "json" })
```

sxml prints:

```text
"{""id"":7,""items"":[1,2],""paid"":true}"
```

### Indented

```xquery
serialize(<order><item/></order>, { "indent": true() })
```

sxml prints:

```text
"<order>
  <item/>
</order>"
```

### The default xml method has no form for a map

```xquery
serialize({ "id": 7 })
```

raises `err:SENR0001`.

## Notes

- The default method is `xml`, which writes no XML declaration (ask for one with `"omit-xml-declaration": false()`) and separates adjacent atomic items with a space: `serialize((1, "two"))` is `"1 two"`. Use `{ "method": "adaptive" }` for a readable rendering of any value, maps and functions included.
- The parameters may also be given as an `output:serialization-parameters` element, as in XSLT and XQuery declarations. An unknown method raises `SEPM0016`.

## Conformance

- **W3C QT4 test suite** (`fn-serialize`): 283 passed, 0 failed, 0 errors, 9 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
- **Declared type:** parameter $options: the specification declares (element(output:serialization-parameters) | map(*))?, sxml item()?

::: details Test suite discrepancies

- `fn-serialize/serialize-csv-002` (XP40, fail). The fixture uses an XML character reference inside an XPath string literal. XPath retains those characters in the CSV input and does not receive a line feed.
- `fn-serialize/serialize-csv-003` (XP40, fail). The fixture uses an XML character reference inside an XPath string literal. XPath retains those characters in the CSV input and does not receive a line feed.
- `fn-serialize/serialize-xml-157` (XP40, fail). The fixture uses an XML character reference inside an XPath string literal. XPath supplies the literal characters, which are invalid as the line-ending parameter.

:::

## See also

[fn:parse-xml](/reference/fn/parse-xml), [fn:parse-json](/reference/fn/parse-json), [fn:xml-to-json](/reference/fn/xml-to-json), [fn:string](/reference/fn/string)
