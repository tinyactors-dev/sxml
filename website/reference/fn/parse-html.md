---
title: fn:parse-html
outline: [2, 3]
---

# fn:parse-html

<span class="ref-badge ref-complete">Complete</span>

Parses HTML the way a web browser does, repairing unclosed and misnested tags, and returns a document node whose elements are in the XHTML namespace.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on HTML Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-html)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-html(
  $value as (xs:string | xs:hexBinary | xs:base64Binary)?,
  $options as map(*)? := {}
) as document-node(*:html)?
```

## When to use it

Use it for real-world HTML that `parse-xml` would reject: scraped pages, HTML e-mail, a CMS field. The tree always has `html` and `head` elements and a `body` (or, for a frameset page, a `frameset`), whatever the input left out. Read a file with `html-doc`.

## Examples

### Tags closed and elements added as a browser would

```xquery
parse-html("<p>One<p>Two<br>three")
```

sxml prints:

```text
<html xmlns="http://www.w3.org/1999/xhtml"><head/><body><p>One</p><p>Two<br/>three</p></body></html>
```

### Paths need the XHTML namespace

```xquery
count(parse-html("<p>One<p>Two")//p), parse-html("<p>One<p>Two")//*:p ! string()
```

sxml prints:

```text
0
"One"
"Two"
```

### Strict parsing

```xquery
parse-html("<p>Two</b>", { "fail-on-error": true() })
```

raises `err:FODC0011`.

## Notes

- `//p` finds nothing because the elements are in `http://www.w3.org/1999/xhtml`: write `//*:p`, or declare the namespace as the default element namespace. Element and attribute names are lowercased, and entities such as `&copy;` are decoded.
- `fail-on-error` follows the HTML standard's notion of a parse error, so even a document without `<!DOCTYPE html>` fails with it. The input may also be bytes; the `encoding` option then names their encoding.

## Conformance

- **W3C QT4 test suite** (`fn-parse-html`): 22 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:html-doc](/reference/fn/html-doc), [fn:parse-xml](/reference/fn/parse-xml), [fn:serialize](/reference/fn/serialize)
