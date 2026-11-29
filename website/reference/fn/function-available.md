---
title: fn:function-available
outline: [2, 3]
---

# fn:function-available

<span class="ref-badge ref-complete">Complete</span>

Tells whether a function of a given name, and optionally a given arity, can be called: a built-in function, a stylesheet function, or an extension function such as the EXSLT ones. XSLT only.

- **Specification:** [XSLT 4.0, Extension Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-function-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:function-available($name as (xs:string | xs:QName), $arity as xs:integer? := ()) as xs:boolean
```

## When to use it

Its main use is in `use-when`, to keep one stylesheet working on processors with different function libraries: `use-when="function-available('exsl:node-set')"`. Pass the arity when it matters, since a function may exist with some numbers of arguments and not others.

## Examples

### Built-in, with and without an arity

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="function-available('parse-csv'), function-available('parse-csv', 1), function-available('parse-csv', 9)"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
true true false
```

### Stylesheet and extension functions

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:xs="http://www.w3.org/2001/XMLSchema"
    xmlns:f="urn:example:functions" xmlns:exsl="http://exslt.org/common">
  <xsl:output method="text"/>
  <xsl:function name="f:double" as="xs:integer">
    <xsl:param name="n" as="xs:integer"/>
    <xsl:sequence select="$n * 2"/>
  </xsl:function>
  <xsl:template match="/">
    <xsl:value-of select="function-available('f:double', 1), function-available('f:double', 2), function-available('exsl:node-set')"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
true false true
```

### A prefix with no namespace declaration

The stylesheet:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="function-available('undeclared:f')"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` reports `err:XTDE1400`.

## Notes

- A name with no prefix is looked up in the standard function namespace, so `function-available('abs')` is true. The `fn` prefix is not declared in a stylesheet unless you declare it; an EQName such as `'Q{urn:example:functions}double'` needs no declaration.
- `apply-templates` is available at arities 1 and 2 in XSLT.

## Conformance

- **W3C XSLT 4.0 test suite** (`function-available`): 12 passed, 0 failed, 0 errors, 2 not run
- **Declared type:** parameter $name: the specification declares (xs:string | xs:QName), sxml xs:anyAtomicType

## See also

[fn:element-available](/reference/fn/element-available), [fn:type-available](/reference/fn/type-available), [fn:system-property](/reference/fn/system-property), [fn:function-lookup](/reference/fn/function-lookup)
