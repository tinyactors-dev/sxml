---
title: fn:unparsed-text-lines
outline: [2, 3]
---

# fn:unparsed-text-lines

<span class="ref-badge ref-complete">Complete</span>

Reads a text resource like `unparsed-text` and returns it as a sequence of lines, one string per line, without the line endings. LF, CR and CRLF all end a line.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unparsed-text-lines)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:unparsed-text-lines(
  $source as xs:string?,
  $options as (xs:string | map(*))? := {}
) as xs:string*
```

## When to use it

The natural way to process line-oriented files: logs, lists, simple key-value files. It takes the `encoding` and `fallback` options of `unparsed-text`; there is no `normalize-newlines`, since every kind of line ending already ends a line.

## Examples

### Every kind of line ending

```xquery
file:write-text("list.txt", "alpha&#10;beta&#13;&#10;gamma&#10;"),
unparsed-text-lines("list.txt")
```

sxml prints:

```text
"alpha"
"beta"
"gamma"
```

### Counting matching lines of a log

```xquery
file:write-text("app.log", "INFO start&#10;ERROR disk full&#10;INFO retry&#10;ERROR disk full"),
count(unparsed-text-lines("app.log")[starts-with(., "ERROR")])
```

sxml prints:

```text
2
```

## Notes

- A newline at the end of the file does not add an empty last line, but an empty line in the middle is an empty string. An empty file gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-unparsed-text-lines`): 58 passed, 0 failed, 0 errors, 6 not run

## See also

[fn:unparsed-text](/reference/fn/unparsed-text), [fn:unparsed-text-available](/reference/fn/unparsed-text-available), [fn:tokenize](/reference/fn/tokenize), [file:read-text-lines](/reference/file/read-text-lines)
