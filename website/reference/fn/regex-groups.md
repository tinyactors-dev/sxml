---
title: fn:regex-groups
outline: [2, 3]
---

# fn:regex-groups

<span class="ref-badge ref-complete">Complete</span>

Returns the captured groups of the current match in an `xsl:matching-substring` as a map: keys are group numbers, or names for named groups, and each value is a record with the group's `value`, its `position` in the input, its `nr` and its `name`. New in XSLT 4.0.

- **Specification:** [XSLT 4.0, Captured Groups](https://qt4cg.org/specifications/xslt-40/Overview.html#func-regex-groups)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:regex-groups() as map((xs:integer | xs:string), fn:captured-group-record)
```

## When to use it

Use it instead of `regex-group` when the text alone is not enough: to know where in the input a group matched, or to tell an optional group that did not match (no entry) from one that matched an empty string.

## Examples

### Values and positions

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:analyze-string select="'Due 2026-11-28'" regex="(\d+)-(\d+)-(\d+)">
      <xsl:matching-substring>
        <xsl:for-each select="1 to 3">
          <xsl:value-of select="regex-groups()(current())?value, regex-groups()(current())?position"/>
          <xsl:text>;</xsl:text>
        </xsl:for-each>
      </xsl:matching-substring>
    </xsl:analyze-string>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
2026 5;11 10;28 13;
```

### An optional group that did not match has no entry

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:map="http://www.w3.org/2005/xpath-functions/map">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:analyze-string select="'ab'" regex="a(x)?(b)">
      <xsl:matching-substring>
        <xsl:value-of select="map:keys(regex-groups())"/>
      </xsl:matching-substring>
    </xsl:analyze-string>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
0 2
```

### Named groups are keyed by name

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:map="http://www.w3.org/2005/xpath-functions/map">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:analyze-string select="'2026-11'" regex="(?&lt;year&gt;\d+)-(?&lt;month&gt;\d+)">
      <xsl:matching-substring>
        <xsl:value-of select="map:keys(regex-groups()), regex-groups()?month?nr"/>
      </xsl:matching-substring>
    </xsl:analyze-string>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
0 year month 2
```

## Notes

- Group 0 is the whole match, so `regex-groups()?0?value` equals `.`. Outside `xsl:matching-substring` the map is empty.

## Conformance

- **W3C XSLT 4.0 test suite** (`regex`): 65 passed, 0 failed, 0 errors, 4 not run
- **Declared type:** result: the specification declares map((xs:integer | xs:string), fn:captured-group-record), sxml map(*)

## See also

[fn:regex-group](/reference/fn/regex-group), [fn:analyze-string](/reference/fn/analyze-string)
