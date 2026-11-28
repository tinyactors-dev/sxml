---
title: fn:last
outline: [2, 3]
---

# fn:last

<span class="ref-badge ref-complete">Complete</span>

Returns the number of items in the sequence being processed: the context size inside a predicate, after `!`, or in an `xsl:for-each`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing the context](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-last)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:last() as xs:integer
```

## When to use it

Its most common use is selecting the last item, `$items[last()]`, and testing for it, `position() = last()`, for example to leave out a separator after the last entry.

## Examples

### The last item

```xquery
(10, 20, 30)[last()]
```

sxml prints:

```text
30
```

### The size of the sequence being processed

```xquery
("a", "b", "c") ! (. || "/" || last())
```

sxml prints:

```text
"a/3"
"b/3"
"c/3"
```

### A separator between items only

With this document as the context item:

```xml
<tags><tag>red</tag><tag>green</tag><tag>blue</tag></tags>
```

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:for-each select="tags/tag">
      <xsl:value-of select="."/>
      <xsl:if test="position() != last()">, </xsl:if>
    </xsl:for-each>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
red, green, blue
```

### No focus, no size

```xquery
last()
```

raises `err:XPDY0002`.

## Notes

- In a path step the size is that of each step's own result: `//item[last()]` is the last `item` child of each parent, not the last item of the document. Write `(//item)[last()]` for that.

## Conformance

- **W3C QT4 test suite** (`fn-last`): 69 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:position](/reference/fn/position), [fn:count](/reference/fn/count), [fn:foot](/reference/fn/foot)
