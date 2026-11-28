---
title: fn:minutes-from-time
outline: [2, 3]
---

# fn:minutes-from-time

<span class="ref-badge ref-complete">Complete</span>

Returns the minutes of an `xs:time`, from 0 to 59.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-minutes-from-time)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:minutes-from-time($value as xs:time?) as xs:integer?
```

## Examples

```xquery
minutes-from-time(xs:time("09:05:00"))
```

sxml prints:

```text
5
```

### Minutes since midnight

```xquery
let $t := xs:time("09:05:00")
return hours-from-time($t) * 60 + minutes-from-time($t)
```

sxml prints:

```text
545
```

## Notes

- It accepts only an `xs:time`; for an `xs:dateTime` use `minutes-from-dateTime`. The empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-minutes-from-time`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:hours-from-time](/reference/fn/hours-from-time), [fn:seconds-from-time](/reference/fn/seconds-from-time), [fn:minutes-from-dateTime](/reference/fn/minutes-from-dateTime)
