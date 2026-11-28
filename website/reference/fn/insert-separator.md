---
title: fn:insert-separator
outline: [2, 3]
---

# fn:insert-separator

<span class="ref-badge ref-complete">Complete</span>

Puts a separator between each pair of adjacent items of a sequence; the separator may be any items, including nodes.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-insert-separator)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:insert-separator($input as item()*, $separator as item()*) as item()*
```

## When to use it

Where `string-join` builds one string, `insert-separator` keeps the items as they are, so it suits markup: list elements separated by `<br/>` or by `", "` text, without turning them into strings.

## Examples

```xquery
insert-separator(("a", "b", "c"), "|")
```

sxml prints:

```text
"a"
"|"
"b"
"|"
"c"
```

### Elements separated by an element

```xquery
<p>{ insert-separator((<b>red</b>, <b>green</b>), <br/>) }</p>
```

sxml prints:

```text
<p><b>red</b><br/><b>green</b></p>
```

### The separator can be a sequence

```xquery
insert-separator((1, 2, 3), (0, 0))
```

sxml prints:

```text
1
0
0
2
0
0
3
```

## Notes

- One item, or none, gets no separator.

## Conformance

- **W3C QT4 test suite** (`fn-insert-separator`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:string-join](/reference/fn/string-join), [fn:insert-before](/reference/fn/insert-before)
