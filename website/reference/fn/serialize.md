---
title: fn:serialize
outline: [2, 3]
---

# fn:serialize

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> This function serializes the supplied input sequence `$input` as described in , returning the serialized representation of the sequence as a string.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-serialize)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on XML Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-serialize)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:serialize(
  $input as item()*,
  $options as (element(output:serialization-parameters) | map(*))? := {}
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-serialize`): 283 passed, 0 failed, 0 errors, 9 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
- **Declared type:** parameter $options: the specification declares (element(output:serialization-parameters) | map(*))?, sxml item()?
