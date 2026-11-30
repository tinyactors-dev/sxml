---
title: fn:current-merge-group
outline: [2, 3]
---

# fn:current-merge-group

<span class="ref-badge ref-complete">Complete</span>

Returns the items that share the current merge key inside an `xsl:merge-action`: all of them, or with a source name only those from that `xsl:merge-source`. XSLT only.

- **Specification:** [XSLT 4.0, The Current Merge Group and Key](https://qt4cg.org/specifications/xslt-40/Overview.html#func-current-merge-group)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:current-merge-group($source as xs:string? := ()) as item()*
```

## When to use it

`xsl:merge` combines inputs that are already sorted by the same key, such as two stock lists sorted by SKU. In the merge action, `current-merge-group()` holds every item with the action's key, and `current-merge-group("shop")` tells you which input contributed what, for example whether an item is missing from one side.

## Examples

### Joining two sorted lists

With this document as the context item:

```xml
<stock><warehouse><item sku="A1" qty="3"/><item sku="C3" qty="1"/></warehouse><shop><item sku="A1" qty="2"/><item sku="B2" qty="4"/></shop></stock>
```

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:merge>
      <xsl:merge-source name="warehouse" select="stock/warehouse/item">
        <xsl:merge-key select="@sku"/>
      </xsl:merge-source>
      <xsl:merge-source name="shop" select="stock/shop/item">
        <xsl:merge-key select="@sku"/>
      </xsl:merge-source>
      <xsl:merge-action>
        <xsl:value-of select="current-merge-key(), sum(current-merge-group()/@qty), count(current-merge-group('shop'))"/>
        <xsl:text>;</xsl:text>
      </xsl:merge-action>
    </xsl:merge>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
A1 5 1;B2 4 1;C3 1 0;
```

## Notes

- Items come in the order of the `xsl:merge-source` elements, then in input order; nothing is deduplicated. Each input must already be sorted by the merge key, or the merge raises `XTDE2220`.
- Outside an `xsl:merge-action` there is no merge group, and the call raises an error; so does a source name that no `xsl:merge-source` of the merge has (`XTDE3490`).

## Conformance

- **W3C XSLT 4.0 test suite** (`merge`): 115 passed, 3 failed, 0 errors, 1 wrong error codes, 1 not run

::: details Test suite discrepancies

- `merge/merge-097` (XT40, fail). The test set labels these fixtures noninteroperable because they require Saxon-specific directory collection URIs with a select query parameter.
- `merge/merge-097s` (XT40, fail). The test set labels these fixtures noninteroperable because they require Saxon-specific directory collection URIs with a select query parameter.
- `merge/merge-097sf` (XT40, fail). The test set labels these fixtures noninteroperable because they require Saxon-specific directory collection URIs with a select query parameter.

:::

## See also

[fn:current-merge-key](/reference/fn/current-merge-key), [fn:current-merge-key-array](/reference/fn/current-merge-key-array), [fn:current-group](/reference/fn/current-group)
