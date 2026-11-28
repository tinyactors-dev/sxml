---
title: fn:identity
outline: [2, 3]
---

# fn:identity

<span class="ref-badge ref-complete">Complete</span>

Returns its argument unchanged.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-identity)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:identity($input as item()*) as item()*
```

## When to use it

On its own it does nothing; it exists to be passed where a function is required and no change is wanted, such as the key of `sort`, or the "do nothing" choice among several functions.

## Examples

```xquery
identity((3, 1, 2))
```

sxml prints:

```text
3
1
2
```

### A key function that keeps each item as it is

```xquery
sort((3, 1, 2), (), identity#1)
```

sxml prints:

```text
1
2
3
```

### Choosing "no change" as one of several functions

```xquery
for $upper in (true(), false())
return for-each(("a", "b"), if ($upper) then upper-case#1 else identity#1)
```

sxml prints:

```text
"A"
"B"
"a"
"b"
```

## Conformance

- **W3C QT4 test suite** (`fn-identity`): 5 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:void](/reference/fn/void), [fn:for-each](/reference/fn/for-each), [fn:sort](/reference/fn/sort)
