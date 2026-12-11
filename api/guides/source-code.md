# Parse source code with tree-sitter or iXML

Use tree-sitter to inspect existing programming languages. Use Invisible XML to define a grammar whose result already has the XML vocabulary your pipeline wants.

## Choose the parser

| Starting point | Choose |
| --- | --- |
| Source in C, JavaScript, Markdown, or another established grammar | [Tree-sitter functions](/reference/tree-sitter/parse) for a concrete syntax tree with source spans and grammar-defined captures. |
| Formula, log, or DSL whose syntax and output you can choose | [`fn:invisible-xml`](/reference/fn/invisible-xml) to describe text syntax with rules and shape the XML produced by them. |
| Source already in XML | Parse XML and use XPath, XQuery or XSLT on its namespaces. |

Tree-sitter is useful for source-aware reporting, extracting declarations, and finding embedded languages. Its syntax tree reflects grammar decisions, while binding, type checking and semantic normalization remain passes you define. The [book](/book/) shows how to move from this kind of parse result to a compiler.

## Query a syntax tree

Use [`tree-sitter:languages`](/reference/tree-sitter/languages) to see the registered language IDs. The packaged CLI includes common grammars such as C, JavaScript, JSON, Markdown, Python, and TypeScript.

```sh
sxml xpath 'tree-sitter:languages()'
```
 Then evaluate [`tree-sitter:parse`](/reference/tree-sitter/parse) with source text and that language. Inspect the returned XML first so your selectors reflect its actual node names and capture data. A grammar that recognizes syntax can produce trees for input with errors, which is useful in an editor. A build step should define what counts as an acceptable parse.

This XQuery gets the name from a JavaScript variable declaration. Save it as `source-code.xq` and run [`sxml xquery source-code.xq`](/reference/cli/xquery) to print `x`.

```xquery
tree-sitter:parse("const x = 1;", "javascript")
  //variable_declarator/identifier[@field = "name"]
  ! string()
```

The CLI supports `--code-language` for [XPath](/reference/cli/xpath#option-code-language), [XQuery](/reference/cli/xquery#option-code-language), and [transform](/reference/cli/transform#option-code-language). Native embedders use [`sxml_source_code_language`](/reference/c/processor#sxml_source_code_language) registrations. JavaScript hosts can load supported Wasm grammars through the source-code feature. The [binding recipes](/guide/javascript-recipes#code-languages) include loading that asset.

## Grammar adapter contract

Keep grammar identity and version with the projected tree. Preserve byte spans against the original encoding used by the parser, including multiline and multibyte input. Validate the grammar ABI and optional highlight, capture and injection queries at registration. Load grammars according to the host's trust policy. Keep a separate normalization pass so grammatical changes need only update the raw-tree adapter and fixtures.
