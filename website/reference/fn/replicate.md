---
title: fn:replicate
outline: [2, 3]
---

# fn:replicate

<span class="ref-badge ref-complete">Complete</span>

Repeats a sequence a given number of times, end to end.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-replicate)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:replicate($input as item()*, $count as xs:nonNegativeInteger) as item()*
```

## When to use it

Handy for padding and filler: `string-join(replicate("-", 20))` draws a rule, `replicate(0, $n)` makes a row of zeros.

## Examples

```xquery
replicate(("a", "b"), 3)
```

sxml prints:

```text
"a"
"b"
"a"
"b"
"a"
"b"
```

### A rule of dashes

```xquery
string-join(replicate("-", 10))
```

sxml prints:

```text
"----------"
```

### A count of zero gives the empty sequence

```xquery
replicate("a", 0)
```

sxml prints:

```text

```

### A negative count is a type error

```xquery
replicate("a", -1)
```

raises `err:XPTY0004`.

## Notes

- Nodes are not copied: the result holds the same node several times, so a union such as `replicate(/, 3) | ()` has one node again.

## Conformance

- **W3C QT4 test suite** (`fn-replicate`): 21 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:insert-separator](/reference/fn/insert-separator), [fn:string-join](/reference/fn/string-join)
