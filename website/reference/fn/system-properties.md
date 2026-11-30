---
title: fn:system-properties
outline: [2, 3]
---

# fn:system-properties

<span class="ref-badge ref-complete">Complete</span>

Returns a map describing the processor: the XPath and XSD versions it implements, its name and version, and which optional features it supports. The keys are QNames, such as `#product-name`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-system-properties)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:system-properties() as map(xs:QName, xs:anyAtomicType)
```

## When to use it

Use it to adapt a query to the processor it runs on, or to log what ran it. Test a feature flag rather than a product name where you can: `system-properties()?(#supports-invisible-xml)`. In XSLT, `system-property` reads one property by name.

## Examples

### Reading one property

```xquery
system-properties()?(#product-name)
```

sxml prints:

```text
"sxml"
```

### Which features are there

```xquery
system-properties()?(#schema-aware), system-properties()?(#supports-file-library)
```

sxml prints:

```text
true()
true()
```

### The keys are QNames, not strings

```xquery
system-properties()?product-name
```

sxml prints:

```text

```

## Notes

- `?product-name` looks up the string `"product-name"` and finds nothing: write the key as a QName literal, `?(#product-name)`.
- sxml reports `#xpath-version` 4 and `#xsd-version` 1.1. Each `#supports-...` flag describes a capability. Decimal arithmetic mode reports false. In the query commands, file-library support requires `--allow-file-access`.
- In XSLT the map also includes keys in the XSLT namespace, such as `#xsl:version`. The map represents capability flags as booleans.

## Conformance

- **W3C QT4 test suite** (`fn-system-properties`): 22 passed, 1 failed, 0 errors, 12 not run
- **The specification's examples:** 1 passed, 0 failed, 2 not run here

::: details Test suite discrepancies

- `fn-system-properties/system-properties-010` (XP40 XQ40, fail). The fixture expects the supported #supports-arithmetic-mode-decimal property to be absent.

:::

## See also

[fn:system-property](/reference/fn/system-property), [fn:available-system-properties](/reference/fn/available-system-properties), [fn:function-available](/reference/fn/function-available)
