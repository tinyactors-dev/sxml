---
title: fn:current
outline: [2, 3]
---

# fn:current

<span class="ref-badge ref-complete">Complete</span>

Returns the item that was the context item when the XPath expression began, before predicates and path steps changed it. XSLT only.

- **Specification:** [XSLT 4.0, Miscellaneous Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-current)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:current() as item()
```

## When to use it

The classic use is a predicate that compares a node to the item being processed: inside `//book[@author = current()/@name]`, a plain `.` would be the book. In a template's match pattern, `current()` is the node being matched.

## Examples

### Comparing with the outer context

With this document as the context item:

```xml
<library><author name="ann"/><author name="bob"/><book author="ann"/><book author="ann"/><book author="bob"/></library>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:for-each select="library/author">
      <xsl:value-of select="@name, count(//book[@author = current()/@name])"/>
      <xsl:text>; </xsl:text>
    </xsl:for-each>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
ann 2; bob 1; 
```

### Not the same as the dot

With this document as the context item:

```xml
<library><author name="ann"/><book author="ann"/></library>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="author">
    <xsl:value-of select="count(//book[@author = ./@name]), count(//book[@author = current()/@name])"/>
  </xsl:template>
  <xsl:template match="text()"/>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
0 1
```

## Notes

- Until a path step, a predicate or `!` changes the focus, `current()` and `.` are the same item. Not available in XQuery or plain XPath (`XPST0017`); there, bind the outer item to a variable (`let $author := .`).

## Conformance

- **W3C XSLT 4.0 test suite** (`current`): 2 passed, 0 failed, 0 errors, 1 not run

## See also

[fn:key](/reference/fn/key), [fn:current-group](/reference/fn/current-group), [fn:apply-templates](/reference/fn/apply-templates)
