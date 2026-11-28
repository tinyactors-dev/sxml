---
title: tree-sitter:parse
outline: [2, 3]
---

# tree-sitter:parse

<span class="ref-badge ref-complete">Complete</span>

Parses program source code with a tree-sitter grammar and returns its syntax tree as an XML document: one element per named node, the tokens and spaces as text, so the string value is the source itself.

- **Defined by:** [sxml: source code as XML](https://sxml.tinyactors.dev/book/source-code.html) (an sxml extension)
- **Namespace:** `urn:sxml:tree-sitter`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
tree-sitter:parse(
  $source as xs:string?,
  $language as xs:string,
  $options as map(*)?
) as document-node()?
```

## When to use it

Use it to query code with XPath, XQuery or XSLT: which functions a module exports, where a function is called, which comments say TODO. The element names are the grammar's node kinds (`function_declaration`, `identifier`), a `field` attribute names the node's role, and `highlight` says what the language's highlighting query makes of it.

## Examples

### A JSON value as a syntax tree

```xquery
tree-sitter:parse('[1, 2]', "json", { "highlights": false() })
```

sxml prints:

```text
<document xmlns:sxml="urn:sxml"><array>[<number>1</number>, <number>2</number>]</array></document>
```

### The names of the functions a script declares

```xquery
tree-sitter:parse('function add(a, b) { return a + b }', "javascript")
  //function_declaration/*[@field = "name"] ! string()
```

sxml prints:

```text
"add"
```

### Where each element is, with positions

```xquery
tree-sitter:parse('x = 1', "python", { "positions": true() })//integer ! (@line, @column) ! string()
```

sxml prints:

```text
"1"
"5"
```

### A language sxml does not have

```xquery
tree-sitter:parse('MOVE 1 TO X.', "cobol")
```

raises `err:unknown-language`.

## Notes

- A syntax error is no error: the tree has an `ERROR` element around what the grammar could not place and an element with `missing="true"` for a token it expected. Test for `//(ERROR | *[@missing])` before trusting the tree.
- Tokens that carry a highlight or a field become `sxml:token` elements in the `urn:sxml` namespace; the other elements are in no namespace. The options are `highlights` (default true), `positions` (default false) and `injections` (default true: code inside code, such as a script in HTML, is parsed with its own grammar).
- The empty sequence as `$source` gives the empty sequence. An XSLT stylesheet declares `xmlns:tree-sitter="urn:sxml:tree-sitter"`.

## Conformance


## See also

[tree-sitter:languages](/reference/tree-sitter/languages), [fn:unparsed-text](/reference/fn/unparsed-text), [fn:parse-xml](/reference/fn/parse-xml)
