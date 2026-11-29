---
title: fn:current-output-uri
outline: [2, 3]
---

# fn:current-output-uri

<span class="ref-badge ref-complete">Complete</span>

Returns the absolute URI of the result the stylesheet is writing at this point: the principal output's, or inside `xsl:result-document` the URI its `href` resolves to. Empty when the output has no URI. XSLT only.

- **Specification:** [XSLT 4.0, The Current Output URI](https://qt4cg.org/specifications/xslt-40/Overview.html#func-current-output-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:current-output-uri() as xs:anyURI?
```

## When to use it

Use it to compute links between result documents (a relative path from one page to another) or to report which file is being written. Pass it as a tunnel parameter when a nested result document needs the outer one's URI.

## Examples

### Writing to standard output there is no URI

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="empty(current-output-uri())"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
true
```

## Notes

- With the `sxml` command, the principal output has a URI only when `--output=FILE` names a file, and `xsl:result-document href` is written, with the URI under it, only with `--result-directory=DIR`.
- In a stylesheet function, dynamic function call, global variable or pattern, the current output URI is absent, so the call returns the empty sequence there.

## Conformance

- **W3C XSLT 4.0 test suite** (`current-output-uri`): 19 passed, 0 failed, 0 errors, 1 not run

## See also

[fn:resolve-uri](/reference/fn/resolve-uri), [fn:base-uri](/reference/fn/base-uri), [fn:static-base-uri](/reference/fn/static-base-uri)
