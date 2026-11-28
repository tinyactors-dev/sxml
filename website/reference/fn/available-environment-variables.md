---
title: fn:available-environment-variables
outline: [2, 3]
---

# fn:available-environment-variables

<span class="ref-badge ref-complete">Complete</span>

Returns the names of the environment variables the evaluation can read with `environment-variable`, in no particular order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-available-environment-variables)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:available-environment-variables() as xs:string*
```

## When to use it

sxml never reads the operating system's environment. The `sxml` command exposes no variables, so this is the empty sequence there; a C program that embeds sxml lists the variables it wants to expose in its dynamic context configuration, and only those appear.

## Examples

### The sxml command exposes none

```xquery
available-environment-variables()
```

sxml prints:

```text

```

## Conformance

- **W3C QT4 test suite** (`fn-available-environment-variables`): 11 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:environment-variable](/reference/fn/environment-variable), [fn:system-properties](/reference/fn/system-properties)
