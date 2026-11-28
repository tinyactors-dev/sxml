---
title: fn:default-language
outline: [2, 3]
---

# fn:default-language

<span class="ref-badge ref-complete">Complete</span>

Returns the language of the evaluation, an `xs:language` such as `"en"`, which `format-date`, `format-integer` and the other formatting functions use when they are given no language.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing the context](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-default-language)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:default-language() as xs:language
```

## When to use it

sxml's default is `"en"`; a program that embeds sxml can set another for each evaluation. Pass a language to the formatting function when the output must not depend on that setting.

## Examples

```xquery
default-language()
```

sxml prints:

```text
"en"
```

### The formatting functions follow it

```xquery
format-date(xs:date("2026-03-28"), "[MNn]") eq
format-date(xs:date("2026-03-28"), "[MNn]", default-language())
```

sxml prints:

```text
true()
```

```xquery
default-language() instance of xs:language
```

sxml prints:

```text
true()
```

## Conformance

- **W3C QT4 test suite** (`fn-default-language`): 6 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:format-date](/reference/fn/format-date), [fn:format-integer](/reference/fn/format-integer), [fn:default-collation](/reference/fn/default-collation)
