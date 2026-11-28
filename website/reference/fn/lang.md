---
title: fn:lang
outline: [2, 3]
---

# fn:lang

<span class="ref-badge ref-complete">Complete</span>

Tests whether a node's language, given by the nearest `xml:lang` attribute on it or an ancestor, is the language you name or a sublanguage of it, ignoring case: `en` matches `en-US`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-lang)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:lang($language as xs:string?, $node as xnode() := .) as xs:boolean
```

## When to use it

Use it to pick the translation for a reader, as in `//title[lang("de")]`. The node is the context item unless you pass it as the second argument.

## Examples

### Inherited, caseless, by prefix up to a hyphen

```xquery
<div xml:lang="en-US"><p/></div>/p ! (lang("en"), lang("EN-us"), lang("en-GB"), lang("fr"))
```

sxml prints:

```text
true()
true()
false()
false()
```

### Choosing a translation

```xquery
<titles><t xml:lang="en">Order</t><t xml:lang="de">Bestellung</t></titles>/t[lang("de")] ! string()
```

sxml prints:

```text
"Bestellung"
```

### No xml:lang anywhere

```xquery
lang("en", <p/>)
```

sxml prints:

```text
false()
```

### Without a context item

```xquery
lang("en")
```

raises `err:XPDY0002`.

## Notes

- `lang("en-US")` does not match `xml:lang="en"`: the attribute must be the named language or longer.

## Conformance

- **W3C QT4 test suite** (`fn-lang`): 46 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:default-language](/reference/fn/default-language)
