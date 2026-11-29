---
title: fn:location
outline: [2, 3]
---

# fn:location

<span class="ref-badge ref-complete">Complete</span>

Returns where a parsed node sits in its source text, as a record of `system-id`, `public-id`, `line-number` and `column-number`, or the empty sequence when the node was not read by the XML parser.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-location)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:location($node as xnode()? := .) as fn:location-record?
```

## When to use it

Use it in validation and linting code to point at the offending line of an input file. In sxml the line and column are those of the `<` that starts an element, or of the first character of a text node.

## Examples

### Line and column of a parsed element

```xquery
location(parse-xml("<order>
  <item/>
</order>")//item)
```

sxml prints:

```text
{"system-id":(),"public-id":(),"line-number":2,"column-number":3}
```

### A document read from a file names it

```xquery
file:write-text("order.xml", "<order/>"),
location(doc("order.xml")/order)?system-id => ends-with("/order.xml")
```

sxml prints:

```text
true()
```

### Constructed nodes have no location

```xquery
location(<item/>)
```

sxml prints:

```text

```

## Notes

- The command line keeps locations only when it needs them: `sxml xpath` and `sxml xquery` keep them automatically when the expression calls `location`, and `--locations=always` or `never` overrides that.
- Schema validation preserves the source locations carried by the input tree.

## Conformance

- **W3C QT4 test suite** (`fn-location`): 5 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:path](/reference/fn/path), [fn:parse-xml](/reference/fn/parse-xml), [fn:doc](/reference/fn/doc), [fn:base-uri](/reference/fn/base-uri)
