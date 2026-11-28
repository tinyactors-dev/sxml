---
title: fn:message
outline: [2, 3]
---

# fn:message

<span class="ref-badge ref-complete">Complete</span>

Writes a value, with an optional label, to a diagnostic output and returns the empty sequence. sxml writes the value (by the adaptive method) to standard error, after the label and a colon when there is a label.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Diagnostic tracing](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-message)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:message($input as item()*, $label as xs:string? := ()) as empty-sequence()
```

## When to use it

Use it to log something alongside the result, such as a warning about unexpected data, without changing what the expression returns: `if ($price lt 1000) then true() else message($price, "unexpected price")`. To see a value that is part of the result, `trace` returns it as well.

## Examples

### Nothing is returned

```xquery
count(message("checked 3 orders", "audit"))
```

sxml prints:

```text
0
```

### A warning inside a predicate

```xquery
let $books := (<book price="12"/>, <book price="1200"/>)
return $books[if (xs:decimal(@price) lt 1000) then true()
              else message(@price, "unexpected price")] ! string(@price)
```

sxml prints:

```text
"12"
```

### In XSLT too

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:sequence select="message('seen', 'note'), 'ok'"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
ok
```

## Notes

- The empty sequence is false in a predicate, so the second example's `message` both logs and drops the expensive book.

## Conformance

- **W3C QT4 test suite** (`fn-message`): 15 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[fn:trace](/reference/fn/trace), [fn:error](/reference/fn/error)
