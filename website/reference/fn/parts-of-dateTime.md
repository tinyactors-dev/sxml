---
title: fn:parts-of-dateTime
outline: [2, 3]
---

# fn:parts-of-dateTime

<span class="ref-badge ref-complete">Complete</span>

Takes a date, time or Gregorian value apart into a map with the keys `year`, `month`, `day`, `hours`, `minutes`, `seconds` and `timezone`; a part the type does not have is the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parts-of-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parts-of-dateTime(
  $value as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
) as fn:dateTime-record?
```

## When to use it

Reach for it when you need several components at once instead of calling `year-from-dateTime`, `month-from-dateTime` and the rest one by one, or to change one component and rebuild the value with `build-dateTime`.

## Examples

### Every part of a dateTime

```xquery
parts-of-dateTime(xs:dateTime("2026-11-28T09:30:07.5-05:00"))
```

sxml prints:

```text
{"year":2026,"month":11,"day":28,"hours":9,"minutes":30,"seconds":7.5,"timezone":xs:dayTimeDuration("-PT5H")}
```

### Missing parts are empty, not absent

```xquery
parts-of-dateTime(xs:gYearMonth("2026-11"))
```

sxml prints:

```text
{"year":2026,"month":11,"day":(),"hours":(),"minutes":(),"seconds":(),"timezone":()}
```

### Reading one field

```xquery
parts-of-dateTime(xs:time("09:30:00"))?hours
```

sxml prints:

```text
9
```

## Notes

- Every key is present in the map, so `map:contains($parts, "day")` is always true; test `empty($parts?day)` instead.

## Conformance

- **W3C QT4 test suite** (`fn-parts-of-dateTime`): 20 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:build-dateTime](/reference/fn/build-dateTime), [fn:year-from-dateTime](/reference/fn/year-from-dateTime), [fn:seconds-from-dateTime](/reference/fn/seconds-from-dateTime)
