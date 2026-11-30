---
title: fn:type-available
outline: [2, 3]
---

# fn:type-available

<span class="ref-badge ref-complete">Complete</span>

Tells whether a schema type of a given name is known to the stylesheet: a built-in type such as `xs:integer` or one from an imported schema. XSLT only.

- **Specification:** [XSLT 4.0, Extension Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-type-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:type-available($name as (xs:string | xs:QName)) as xs:boolean
```

## When to use it

Use it in `use-when` to guard code that needs a type only some processors or schemas provide, such as XSD 1.1 types or the types of an `xsl:import-schema`.

## Examples

### Built-in and unknown types

The stylesheet:

```xml
<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:my="urn:example:types">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="type-available('xs:integer'), type-available('xs:dateTimeStamp'), type-available('my:order-id')"/>
  </xsl:template>
</xsl:stylesheet>
```

`sxml transform` prints:

```text
true true false
```

## Notes

- A name without a prefix takes the default namespace for elements and types, normally no namespace, so `type-available('integer')` is false: write `'xs:integer'`, with the `xs` prefix declared.

## Conformance

- **W3C XSLT 4.0 test suite** (`type-available`): 5 passed, 1 failed, 0 errors, 2 not run
- **Declared type:** parameter $name: the specification declares (xs:string | xs:QName), sxml xs:anyAtomicType

::: details Test suite discrepancies

- `type-available/type-available-0151` (XT40, fail). The legacy fixture assumes that xs:dateTimeStamp is unavailable. It is an available schema type in sxml.

:::

## See also

[fn:function-available](/reference/fn/function-available), [fn:element-available](/reference/fn/element-available), [fn:xsd-validator](/reference/fn/xsd-validator)
