---
title: fn:snapshot
outline: [2, 3]
---

# fn:snapshot

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a copy of a sequence, retaining copies of the ancestors and descendants of any node in the input sequence, together with their attributes and namespaces.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-snapshot)

- **Specification:** [XSLT 4.0, Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-snapshot)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:snapshot($input as item()* := .) as item()*
```

## Conformance

- **W3C XSLT 4.0 test suite** (`snapshot`): 35 passed, 0 failed, 0 errors, 0 not run
