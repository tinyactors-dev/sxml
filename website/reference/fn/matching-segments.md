---
title: fn:matching-segments
outline: [2, 3]
---

# fn:matching-segments

<span class="ref-badge ref-complete">Complete</span>

Returns one map per match of a regular expression in a string, with the matched `substring`, its `position`, and its captured `groups` keyed by number or by name.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-matching-segments)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:matching-segments(
  $value as xs:string?,
  $pattern as xs:string,
  $flags as xs:string? := ""
) as fn:matching-segment-record*
```

## When to use it

Use it to extract values with their positions, or several groups of each match, as maps you can query with `?`. It is the map-based counterpart of `analyze-string`, which returns XML elements and also keeps the text between the matches.

## Examples

### Each match and where it starts

```xquery
matching-segments("The cat sat", "\w+") ! (?substring || "@" || ?position)
```

sxml prints:

```text
"The@1"
"cat@5"
"sat@9"
```

### A record with its groups

```xquery
matching-segments("A1,C15", "([A-Z])([0-9]+)")[2]
```

sxml prints:

```text
{"substring":"C15","position":4,"groups":{1:{"value":"C","position":4,"nr":1,"name":()},2:{"value":"15","position":5,"nr":2,"name":()}}}
```

### Named groups are keyed by name

```xquery
matching-segments("2026-11", "(?<year>\d+)-(?<month>\d+)")?groups?month?value
```

sxml prints:

```text
"11"
```

### No match, no records

```xquery
empty(matching-segments("no digits", "\d+"))
```

sxml prints:

```text
true()
```

## Notes

- A pattern that can match the empty string returns zero-length matches too: `matching-segments((), "b?")` is one record with an empty `substring`.

## Conformance

- **W3C QT4 test suite** (`fn-matching-segments`): 39 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 12 passed, 0 failed, 0 not run here

## See also

[fn:analyze-string](/reference/fn/analyze-string), [fn:matches](/reference/fn/matches), [fn:replace](/reference/fn/replace), [fn:tokenize](/reference/fn/tokenize), [fn:regex](/reference/fn/regex)
