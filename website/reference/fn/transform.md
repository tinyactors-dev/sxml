---
title: fn:transform
outline: [2, 3]
---

# fn:transform

<span class="ref-badge ref-complete">Complete</span>

Runs an XSLT stylesheet from inside XPath or XQuery and returns its results as a map: the principal result under the key `output`, secondary result documents under their URIs.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Dynamic evaluation](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-transform)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:transform($options as map(*)) as map(*)
```

## When to use it

Use it when a query needs a stylesheet's work as one step of a larger job, for example to render a document it has just assembled. The options map names the stylesheet (`stylesheet-node`, `stylesheet-text` or `stylesheet-location`), the input (`source-node`), how to start (`initial-template`, `initial-mode`), the parameters (`stylesheet-params`, keyed by QName) and the form of the results (`delivery-format`: `document`, `serialized` or `raw`).

## Examples

### A stylesheet built in the query, applied to a document

```xquery
let $xsl := <xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:param name="currency" select="'EUR'"/>
  <xsl:template match="/">
    <total><xsl:value-of select="sum(//@price), $currency"/></total>
  </xsl:template>
</xsl:stylesheet>
return transform({
  "stylesheet-node": $xsl,
  "source-node": document { <order><item price="3"/><item price="4"/></order> },
  "stylesheet-params": { QName("", "currency"): "USD" }
})?output
```

sxml prints:

```text
<total>7 USD</total>
```

### A stylesheet file, with no source: the initial template runs

```xquery
file:write-text("hello.xsl", '<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:template name="xsl:initial-template"><hello/></xsl:template>
</xsl:stylesheet>'),
transform({ "stylesheet-location": "hello.xsl" })?output
```

sxml prints:

```text
<hello/>
```

### Results as a string

```xquery
transform({
  "stylesheet-text": '<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"><xsl:output omit-xml-declaration="yes"/><xsl:template match="/"><n><xsl:value-of select="count(//*)"/></n></xsl:template></xsl:stylesheet>',
  "source-node": parse-xml("<a><b/></a>"),
  "delivery-format": "serialized"
})?output
```

sxml prints:

```text
"<n>2</n>"
```

### No stylesheet given

```xquery
transform({ "source-node": document { <a/> } })
```

raises `err:FOXT0002`.

## Notes

- An error inside the stylesheet keeps its XSLT code: a `xsl:message terminate="yes"` surfaces as `XTMM9000`, which `try`/`catch` can catch in the calling query.
- Inside a direct element constructor in XQuery, curly braces are XQuery's: an attribute value template meant for XSLT must be written with doubled braces, or use `xsl:value-of` as above.
- Set `enable-trace` to `false()` to suppress the stylesheet’s `fn:trace` diagnostics. The trace calls still return their inputs.

## Conformance

- **W3C QT4 test suite** (`fn-transform`): 131 passed, 2 failed, 0 errors, 4 not run

::: details Test suite discrepancies

- `fn-transform/fn-transform-27` (XP40 XQ40, fail). F&O 4.0 says the cache option has no effect on the transformation result. The fixture requires two calls to use different dates or times.
- `fn-transform/fn-transform-82e` (XP40 XQ40, fail). The fixture accepts only XSLT version 2.0 or 3.0 in the output. The processor reports 4.0.

:::

## See also

[fn:load-xquery-module](/reference/fn/load-xquery-module), [fn:parse-xml](/reference/fn/parse-xml), [fn:serialize](/reference/fn/serialize)
