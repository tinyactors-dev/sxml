---
title: fn:regex-group
outline: [2, 3]
---

# fn:regex-group

<span class="ref-badge ref-complete">Complete</span>

Returns the text a capturing group matched, inside the `xsl:matching-substring` of an `xsl:analyze-string`: `regex-group(1)` for the first group, `regex-group(0)` for the whole match. XSLT only.

- **Specification:** [XSLT 4.0, Captured Groups](https://qt4cg.org/specifications/xslt-40/Overview.html#func-regex-group)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:regex-group($group as (xs:integer | xs:string)) as xs:string
```

## When to use it

The classic way to pull parts out of a match and rearrange or wrap them. When you also need where a group matched, or whether an optional group took part at all, use `regex-groups`.

## Examples

### Reordering the parts of a date

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:analyze-string select="'Due 2026-11-28, paid 2026-12-01'" regex="(\d+)-(\d+)-(\d+)">
      <xsl:matching-substring>
        <xsl:value-of select="regex-group(3), regex-group(2), regex-group(1)" separator="."/>
      </xsl:matching-substring>
      <xsl:non-matching-substring>
        <xsl:value-of select="."/>
      </xsl:non-matching-substring>
    </xsl:analyze-string>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
Due 28.11.2026, paid 01.12.2026
```

### A group by its name

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:analyze-string select="'order 4711'" regex="order (?&lt;id&gt;\d+)">
      <xsl:matching-substring>
        <xsl:value-of select="regex-group('id')"/>
      </xsl:matching-substring>
    </xsl:analyze-string>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
4711
```

## Where sxml differs from the specification

XSLT 4.0 reads a named group only by its name: its number gives `""`, as `regex-groups()` has no entry for that number. sxml also returns the named group's text for its number.

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:analyze-string select="'order 4711'" regex="order (?&lt;id&gt;\d+)">
      <xsl:matching-substring>
        <xsl:value-of select="'[' || regex-group(1) || ']'"/>
      </xsl:matching-substring>
    </xsl:analyze-string>
  </xsl:template>
</xsl:stylesheet>
```

sxml today prints:

```text
[4711]
```

## Notes

- It never fails: a group that does not exist or did not take part in the match gives `""`, as does any call in `xsl:non-matching-substring` or outside `xsl:analyze-string`. Named groups (XSLT 4.0) are read by name, `regex-group('id')`.

## Conformance

- **W3C XSLT 4.0 test suite** (`regex`): 65 passed, 0 failed, 0 errors, 4 not run

## See also

[fn:regex-groups](/reference/fn/regex-groups), [fn:analyze-string](/reference/fn/analyze-string), [fn:replace](/reference/fn/replace)
