---
title: fn:jkey
outline: [2, 3]
---

# fn:jkey

<span class="ref-badge ref-complete">Complete</span>

Returns the key under which a JNode sits in its parent: the map key for an entry of a map, the 1-based position for a member of an array, and the empty sequence for a root JNode.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JNodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-jkey)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:jkey($input as jnode()? := .) as xs:anyAtomicType?
```

## When to use it

Use it after a path search through JSON to report or act on where the matches were, for example the positions of the array members that pass a test. It takes the context item when called without an argument, so `=!> jkey()` and `! jkey()` read naturally at the end of a path.

## Examples

### Positions of the integers in an array

```xquery
[ 1, 3, 4.5, 7, "eight", 10 ]/jnode(*, xs:integer) ! jkey()
```

sxml prints:

```text
1
2
4
6
```

### Map keys, only for entries that exist

```xquery
{ "Mo": "Monday", "Tu": "Tuesday", "We": "Wednesday" }/child::{ "Mo", "We", "Fr" } ! jkey()
```

sxml prints:

```text
"Mo"
"We"
```

### A root JNode has no key

```xquery
jkey(jtree({ "a": 1 }))
```

sxml prints:

```text

```

### Only JNodes have keys

```xquery
jkey("Mo")
```

raises `err:XPTY0004`.

## Conformance

- **W3C QT4 test suite** (`fn-jkey`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:jvalue](/reference/fn/jvalue), [fn:jtree](/reference/fn/jtree), [fn:path](/reference/fn/path), [map:keys](/reference/map/keys)
