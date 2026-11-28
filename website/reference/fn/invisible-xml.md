---
title: fn:invisible-xml
outline: [2, 3]
---

# fn:invisible-xml

<span class="ref-badge ref-complete">Complete</span>

Compiles an Invisible XML grammar into a parser function. Calling the function on a string parses it by the grammar and returns the parse as an XML document.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on Invisible XML](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-invisible-xml)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:invisible-xml(
  $grammar as (xs:string | element(Q{}ixml))? := (),
  $options as map(*)? := {}
) as fn($input as xs:string) as item()
```

## When to use it

Use it to give structure to text formats that are neither XML nor JSON: dates, identifiers, small configuration languages, log lines. Compile the grammar once, keep the function in a variable, and call it for every input.

## Examples

### A grammar for year and month

```xquery
let $date := invisible-xml("date: year, -'-', month. year: ['0'-'9']+. month: ['0'-'9']+.")
return $date("2026-11")
```

sxml prints:

```text
<date><year>2026</year><month>11</month></date>
```

### A nonterminal as an attribute

```xquery
invisible-xml("date: @year, -'-', month. year: ['0'-'9']+. month: ['0'-'9']+.")("2026-11")
```

sxml prints:

```text
<date year="2026"><month>11</month></date>
```

### Input the grammar does not match

```xquery
invisible-xml("date: year, -'-', month. year: ['0'-'9']+. month: ['0'-'9']+.")("2026/11")
  /*/@*:state/string()
```

sxml prints:

```text
"failed"
```

### Failing loudly instead

```xquery
invisible-xml("year: ['0'-'9']+.", { "fail-on-error": true() })("20x6")
```

raises `err:FOIX0002`.

## Notes

- Input that does not match is not an error by default: the parser returns a document whose root has `ixml:state="failed"` (in the namespace `http://invisiblexml.org/NS`) and says where parsing stopped. A grammar that is not valid ixml raises `FOIX0001` when `invisible-xml` is called.
- `invisible-xml(())` is a parser for the ixml grammar language itself: it turns a grammar into its XML form.

## Conformance

- **W3C QT4 test suite** (`fn-invisible-xml`): 16 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:analyze-string](/reference/fn/analyze-string), [fn:parse-xml](/reference/fn/parse-xml), [fn:parse-csv](/reference/fn/parse-csv)
