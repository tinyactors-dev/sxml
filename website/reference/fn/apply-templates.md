---
title: fn:apply-templates
outline: [2, 3]
---

# fn:apply-templates

<span class="ref-badge ref-complete">Complete</span>

Applies the stylesheet's template rules to items from inside an XPath expression and returns what they produce, as the `xsl:apply-templates` instruction does. New in XSLT 4.0.

- **Specification:** [XSLT 4.0, The apply-templates Function](https://qt4cg.org/specifications/xslt-40/Overview.html#func-apply-templates)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:apply-templates($select as item()*, $options as map(*)? := {}) as item()*
```

## When to use it

Use it where an instruction cannot go: in a `select`, a predicate, a function argument, or to process the results further (`apply-templates(order) => string-join(",")`). Unlike the instruction it can choose the mode and the parameter names at run time, from values in the `mode` and `params` options.

## Examples

### Template results as values

With this document as the context item:

```xml
<orders><order id="1"/><order id="2"/><order id="3"/></orders>
```

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="apply-templates(orders/order) => string-join(',')"/>
  </xsl:template>
  <xsl:template match="order">
    <xsl:sequence select="'#' || @id"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
#1,#2,#3
```

### A mode and a parameter

With this document as the context item:

```xml
<orders><order id="1"/><order id="2"/></orders>
```

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:mode name="label" visibility="public"/>
  <xsl:template match="/">
    <xsl:value-of select="apply-templates(orders/order[1], { 'mode': #label, 'params': { #prefix: 'Order ' } })"/>
  </xsl:template>
  <xsl:template match="order" mode="label">
    <xsl:param name="prefix" select="''"/>
    <xsl:sequence select="$prefix || @id"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
Order 1
```

## Where sxml differs from the specification

Modes are private by default, and the specification makes a call that selects a private mode a dynamic error (`XTDE0565`). sxml raises it only for a mode the stylesheet does not declare, and accepts a declared private mode.

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:mode name="label"/>
  <xsl:template match="/">
    <xsl:value-of select="apply-templates(orders/order, { 'mode': #label })"/>
  </xsl:template>
  <xsl:template match="order" mode="label">
    <xsl:sequence select="'Order ' || @id"/>
  </xsl:template>
</xsl:stylesheet>
```

sxml today prints:

```text
Order 1
```

## Notes

- Without a `mode` option the function uses the unnamed mode, not the stylesheet's `default-mode`. Declare a named mode with `xsl:mode visibility="public"` to use it here, as the specification asks; a mode the stylesheet does not declare raises `XTDE0565`.
- Parameter names in `params` and `tunnel-params` are QNames: `{ #prefix: 'Order ' }`; a string key such as `'prefix'` binds no parameter.

## Conformance

- **W3C XSLT 4.0 test suite** (`apply-templates-fn`): 5 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:current](/reference/fn/current), [fn:current-group](/reference/fn/current-group)
