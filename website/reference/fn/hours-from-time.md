---
title: fn:hours-from-time
outline: [2, 3]
---

# fn:hours-from-time

<span class="ref-badge ref-complete">Complete</span>

Returns the hour of an `xs:time`, from 0 to 23, in the time's own timezone.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-hours-from-time)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:hours-from-time($value as xs:time?) as xs:integer?
```

## Examples

```xquery
hours-from-time(xs:time("23:59:59-03:00"))
```

sxml prints:

```text
23
```

### 24:00:00 is midnight, hour 0

```xquery
hours-from-time(xs:time("24:00:00"))
```

sxml prints:

```text
0
```

### Opening hours from attributes

With this document as the context item:

```xml
<shop opens="08:30:00" closes="18:00:00"/>
```

```xquery
hours-from-time(xs:time(/shop/@closes)) - hours-from-time(xs:time(/shop/@opens))
```

sxml prints:

```text
10
```

## Notes

- It accepts only an `xs:time`; for an `xs:dateTime` use `hours-from-dateTime`. To get a duration between two times, subtract them: `xs:time("18:00:00") - xs:time("08:30:00")`.

## Conformance

- **W3C QT4 test suite** (`fn-hours-from-time`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:minutes-from-time](/reference/fn/minutes-from-time), [fn:seconds-from-time](/reference/fn/seconds-from-time), [fn:hours-from-dateTime](/reference/fn/hours-from-dateTime)
