---
title: fn:copy-of
outline: [2, 3]
---

# fn:copy-of

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a deep copy of the sequence supplied as the `$input` argument, or of the context item if the argument is absent.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-copy-of)

- **Specification:** [XSLT 4.0, Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-copy-of)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:copy-of($input as item()* := .) as item()*
```

## Conformance

- **W3C XSLT 4.0 test suite** (`copy-of`): 13 passed, 0 failed, 0 errors, 0 not run
