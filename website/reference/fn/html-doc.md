---
title: fn:html-doc
outline: [2, 3]
---

# fn:html-doc

<span class="ref-badge ref-complete">Complete</span>

Reads an HTML file at a URI and parses it as a browser would, returning a document node with elements in the XHTML namespace. It is `unparsed-binary` followed by `parse-html`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on HTML Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-html-doc)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:html-doc($source as xs:string?, $options as map(*)? := {}) as document-node(*:html)?
```

## When to use it

Use it to extract data from saved web pages or generated HTML reports. It takes the options of `parse-html`, including `encoding` for files that do not declare their own.

## Examples

### The items of a list in a page

```xquery
file:write-text("page.html", "<h1>Menu</h1><ul><li>Tea<li>Coffee</ul>"),
html-doc("page.html")//*:li ! string()
```

sxml prints:

```text
"Tea"
"Coffee"
```

### A file that is not there

```xquery
html-doc("missing.html")
```

raises `err:FOUT1170`.

## Notes

- The elements are in the XHTML namespace, so paths need `*:` or a namespace declaration: `//*:li`, not `//li`. `html-doc(())` is the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-html-doc`): 9 passed, 1 failed, 0 errors, 0 not run

::: details Test suite discrepancies

- `fn-html-doc/html-doc-010` (XP40 XQ40, fail). The start and end tags match. A colon is accepted by the HTML tokenizer in a tag name and escaped during construction of the XML-compatible name. The fixture expects an HTML parse error.

:::

## See also

[fn:parse-html](/reference/fn/parse-html), [fn:doc](/reference/fn/doc), [fn:unparsed-binary](/reference/fn/unparsed-binary)
