# sxml

`sxml` is the command-line program of the sxml library. It checks XML
1.0 and 1.1 documents, validates them against DTDs and XSD 1.1 schemas,
evaluates XPath 4.0 expressions and XQuery 4.0 queries (with the Update
Facility and Full Text), runs XSLT 4.0 stylesheets (streamed when the
stylesheet allows it), and writes the results to standard output or to
the file that `--output` names. Every optional feature of the library is
in it: HTML parsing, Invisible XML, EXI, `fn:transform`, EXPath Binary, UCA
collations, time zones, and languages and calendars in the formatting
functions; EXPath File with `--allow-file-access`.

```console
$ sxml xpath --context-item=books.xml '//book[@year < 1980]/title/string()'
"Godel, Escher, Bach"
"The Art of Computer Programming"
```

- [Install](#install)
- [Usage](#usage)
- [Sample files](#sample-files)
- Commands: [xpath](#sxml-xpath), [xquery](#sxml-xquery),
  [transform](#sxml-transform), [serialize](#sxml-serialize),
  [encode](#sxml-encode), [decode](#sxml-decode), [check](#sxml-check), [validate](#sxml-validate),
  [version](#sxml-version), [help](#sxml-help)
- [Exit codes](#exit-codes)

The design rules that every command follows are in
[docs/CLI.md](../../docs/CLI.md).

## Install

`sxml` comes as an archive for Linux, macOS and Windows on x86_64 and
AArch64, and as a WASI module; the "Install" section of the repository's
README.md says how to install one and how `mise run dist` builds them.
Or build `sxml` from the repository with CMake 3.24 or later, Ninja and
a C17 compiler:

```sh
cmake --preset release
cmake --build --preset release
export PATH="$PWD/build/release/apps:$PATH"
sxml --version
```

## Usage

```
sxml [-h | --help | --version] COMMAND [ARGUMENT...]
```

- Options before COMMAND belong to `sxml`. Options after it belong to the
  command.
- Write long options as `--name=value` or `--name value`. `-h` is
  `--help`.
- Options and operands can be mixed. `--` ends the options: every argument
  after it is an operand, also when it starts with `-`.
- A FILE operand of `-` reads standard input. `sxml` reads standard input
  only then.
- `sxml COMMAND --help` and `sxml help COMMAND` show the help of one
  command. `--help` wins over all other arguments.
- Results go to standard output. Errors and diagnostics go to standard
  error.
- `sxml` reads documents, schemas, modules and stylesheets from local files
  only. It does not use the network and reads no configuration files.
- `sxml` writes a file only when an option names it: `--output=FILE`
  (`-o FILE`) for the result of `xpath`, `xquery`, `transform`,
  `serialize`, `encode` and `decode`, `--result-directory=DIR` for the result documents of
  `transform`, `--allow-put` for `fn:put` in `xquery`, and
  `--allow-file-access` for the EXPath File functions. Each file is
  written only when the command succeeds, in one step (through a
  temporary file beside it), and replaces an existing file only with
  `--force`.

## Sample files

The examples on this page use these files.

`books.xml`:

```xml
<books>
  <book year="1979"><title>Godel, Escher, Bach</title><price>22.50</price></book>
  <book year="1968"><title>The Art of Computer Programming</title><price>180.00</price></book>
  <book year="1986"><title>Structure and Interpretation of Computer Programs</title><price>55.00</price></book>
</books>
```

`titles.xq`:

```xquery
<titles>{
  for $book in //book
  order by xs:integer($book/@year)
  return <title year="{$book/@year}">{string($book/title)}</title>
}</titles>
```

`list.xsl`:

```xml
<xsl:stylesheet version="4.0" expand-text="yes" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="html" indent="yes"/>
  <xsl:param name="heading" select="'Books'"/>
  <xsl:template match="/books">
    <html>
      <body>
        <h1>{$heading}</h1>
        <ul>
          <xsl:apply-templates select="book">
            <xsl:sort select="title"/>
          </xsl:apply-templates>
        </ul>
      </body>
    </html>
  </xsl:template>
  <xsl:template match="book">
    <li>{title} ({@year})</li>
  </xsl:template>
</xsl:stylesheet>
```

`hello.xsl`:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template name="xsl:initial-template">Hello from XSLT 4.0</xsl:template>
</xsl:stylesheet>
```

`chapters.xsl`, which writes one page for each book as a result
document:

```xml
<xsl:stylesheet version="4.0" expand-text="yes" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="html"/>
  <xsl:template match="/books">
    <ul>
      <xsl:for-each select="book">
        <xsl:variable name="page" select="'books/' || @year || '.html'"/>
        <xsl:result-document href="{$page}" method="html">
          <h1>{title}</h1>
        </xsl:result-document>
        <li><a href="{$page}">{title}</a></li>
      </xsl:for-each>
    </ul>
  </xsl:template>
</xsl:stylesheet>
```

`page.xml`:

```xml
<html><head><title>Hi</title></head><body><p>One<br/>two</p></body></html>
```

`books.xsd`, an XSD schema for `books.xml`:

```xml
<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="books">
    <xs:complexType>
      <xs:sequence>
        <xs:element name="book" type="book" maxOccurs="unbounded"/>
      </xs:sequence>
    </xs:complexType>
  </xs:element>
  <xs:complexType name="book">
    <xs:sequence>
      <xs:element name="title" type="xs:string"/>
      <xs:element name="price" type="xs:decimal"/>
    </xs:sequence>
    <xs:attribute name="year" type="xs:gYear" use="required"/>
  </xs:complexType>
</xs:schema>
```

`orders.xml`:

```xml
<orders>
  <order id="1"><customer>c1</customer><total>37.01</total></order>
  <order id="2"><customer>c2</customer><total>74.02</total></order>
  <order id="3"><customer>c3</customer><total>111.03</total></order>
</orders>
```

`total.xsl`, which streams its input:

```xml
<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:mode streamable="yes"/>
  <xsl:output method="text"/>
  <xsl:template match="/orders">
    <xsl:value-of select="format-number(sum(order/total), '#,##0.00')"/>
  </xsl:template>
</xsl:stylesheet>
```

`shop.html`:

```html
<!doctype html><title>Shop</title>
<table><tr><td>Tea<td>3.50
<tr><td>Coffee<td>4.20</table>
```

`date.ixml`, an Invisible XML grammar:

```
date: day, -" ", month, -" ", year.
day: digit, digit?.
month: "January"; "February"; "March"; "April"; "May"; "June";
       "July"; "August"; "September"; "October"; "November"; "December".
year: digit, digit, digit, digit.
-digit: ["0"-"9"].
```

`reviews.xml`:

```xml
<reviews>
  <review id="1">The parser handled every document we tried.</review>
  <review id="2">Parsing large files was slow at first.</review>
  <review id="3">Streaming keeps memory flat, even for huge inputs.</review>
</reviews>
```

`bad-books.xml`, which is not valid against `books.xsd`:

```xml
<books>
  <book year="1979"><title>Godel, Escher, Bach</title><price>cheap</price></book>
  <book year="soon"><price>180.00</price></book>
</books>
```

## sxml xpath

Evaluate an XPath 4.0 expression.

```
sxml xpath [--context-item=FILE] [--param=NAME=VALUE]... [--method=METHOD] [--locations=WHEN] [--input-format=FORMAT] [--direct-xml] [EXI OPTIONS] [--allow-file-access] [--collection=DIR] [--code-language=LIBRARY]... [--output=FILE] [--force] EXPRESSION
```

`sxml xpath` evaluates EXPRESSION as XPath 4.0, with the F&O 4.0 function
library, and writes the result to standard output. By default, the
adaptive output method writes the result, one item on each line.

| Option | Description |
| --- | --- |
| `--context-item=FILE` | Parse FILE and make it the context item. Without this option, there is no context item. |
| `--param=NAME=VALUE` | Bind `$NAME` to `xs:untypedAtomic(VALUE)`. Repeatable. |
| `--method=METHOD` | Serialization method: `adaptive` (default), `xml`, `xhtml`, `html`, `text`, `json` or `csv`, each with its default parameters |
| `--locations=WHEN` | Whether the documents read keep the line and column of each node, for `fn:location`: `automatic` (default) when the expression calls `fn:location` or can look up functions, `always`, or `never`. They cost 32 bytes a node. |
| `--input-format=FORMAT` | Format of the `--context-item` document: `xml` (default) or `exi`, an EXI stream read with the [EXI options](#exi-options) |
| `--direct-xml` | Scan XML context-item content directly into the tree builder. The reader is experimental. The document header and DTD declarations use the existing parser. |
| `--allow-file-access` | Let the expression read and write files with the EXPath File functions (`file:`). Without this option, they do not exist. |
| `--collection=DIR` | Make the XML files of the directory DIR the default collection, for `fn:collection()` and `fn:uri-collection()`. DIR may be followed by the parameters of a collection URI, as in `--collection='docs?recurse=yes'`. |
| `--code-language=LIBRARY` | Load a tree-sitter grammar for `tree-sitter:parse` from the shared library LIBRARY, with the queries in the directory `queries` beside it (or `../queries/NAME`). The language is named after the file: `libtree-sitter-rust.so` and `rust.so` are `rust`. Repeatable. See the book's chapter [Source Code as XML](../../docs/book/src/source-code.md#supplying-your-own-language). |
| `--output=FILE`, `-o FILE` | Write the result to FILE instead of standard output: the same bytes, written only when the expression succeeds |
| `--force` | Let `--output` replace a file that exists. Without it, an existing FILE is an error (exit 3) and stays as it is. |

- `fn:doc` and the other resource functions (`fn:html-doc`,
  `fn:unparsed-text`, `fn:json-doc` and others) read local files. The
  static base URI is the working directory's file URI
  (`file:///DIRECTORY/`), so a relative name such as `html-doc("page.html")`
  is a file in the working directory.
- The EXPath Binary 4.0 functions are available with the prefix `bin`
  (`http://expath.org/ns/binary`). With `--allow-file-access`, the EXPath
  File 4.0 functions are available with the prefix `file`
  (`http://expath.org/ns/file`). Relative paths are resolved against the
  working directory.
- XQuery and XPath Full Text 3.0 is part of the expression language, as
  in [sxml xquery](#sxml-xquery): `contains text`, and score variables
  in for bindings (`for $b score $s in //book[. contains text "web"]`);
  stop word lists and thesauri by URI are read as local files.
- `tree-sitter:parse(SOURCE, LANGUAGE, OPTIONS)` parses source code with a
  tree-sitter grammar (`c`, `css`, `go`, `html`, `javascript`, `json`,
  `markdown`, `markdown_inline`, `python`, `tsx`, `typescript`, and those
  `--code-language` loads; `tree-sitter:languages()` lists them) into a
  document: one element per named node of the syntax tree, named by its
  kind, with `field` and `highlight` attributes, and the code's text, so
  that `string()` of the document is the source. Code inside code (a
  Markdown code block, an HTML `script`) is parsed with its own language
  unless the option `injections` is false. The option `positions` adds
  `line` and `column` attributes. The prefix `tree-sitter` is bound to
  `urn:sxml:tree-sitter`, the functions' namespace, and `sxml` to
  `urn:sxml`, the namespace of the `sxml:token` elements.
- `exi:serialize(INPUT, OPTIONS)` writes INPUT as an EXI stream (an
  `xs:base64Binary`) and `exi:parse(STREAM, OPTIONS)` reads one into a
  document; the EXI options are the `options` entry, an EXI options
  document (`<header xmlns="http://www.w3.org/2009/exi">...</header>`).
  The output method `exi:exi` writes the result as EXI to `--output`
  (`declare option output:method 'exi:exi';`, `<xsl:output
  method="exi:exi"/>`). The prefix `exi` is bound to `urn:sxml:exi`.
- `graph:*` (`urn:sxml:graph`, prefix `graph`) runs deterministic graph
  and dataflow algorithms over adjacency maps (`map(*)` from atomic
  vertex keys to sequences or arrays of atomic successor keys, where
  each edge `u -> v` means `u` precedes `v`): `graph:transpose`,
  `graph:reachable` (`order`: `"bfs"`, `"preorder"`, `"postorder"`,
  `"rpo"`; `include-roots`), `graph:topological-sort` (`graph:cycle` on
  cycles), `graph:scc` (condensation DAG in topological order),
  `graph:dominators` (returning `idom`, `children`, `frontiers`, and
  `rpo`), `graph:dominates`, `graph:shortest-path`, and
  `graph:fixpoint` (priority-worklist iterative fixpoint with `equal`,
  `seeds`, and `max-iterations`).
- `lex:compile(SPEC)`, `lex:tokenize(LEXER, TEXT, OPTIONS?)`,
  `lex:next(LEXER, TEXT, OFFSET, OPTIONS?)`, and
  `lex:scan-until(LEXER, TEXT, OFFSET, TRIGGERS, OPTIONS?)`
  (`urn:sxml:lex`, prefix `lex`) compile one or more named lexical
  modes (`modes` map or single-mode `rules` array; each rule has
  `kind`, `pattern`, and optional `skip`, `emit`, `bol`, and
  `goto`/`push`/`pop`) into a multi-mode DFA record with
  default-option shorthands `?tokenize($text)`, `?next($text,
  $offset)`, and `?scan-until($text, $offset, $triggers)`
  (native-speed scanning that coalesces non-trigger tokens into a
  single passthrough string until a trigger kind or map key is hit;
  all three accept `mode` or `mode-stack` options, and `next` and
  `scan-until` return both `mode` and `mode-stack` so nested modes
  round-trip across calls).
- `fn:invisible-xml` compiles an Invisible XML grammar (ixml notation,
  or its XML form as an `ixml` element) and returns a function that
  parses strings with it into documents; a string the grammar does not
  describe gives a document with `ixml:state="failed"`, or
  `err:FOIX0002` with the option `fail-on-error`.
- `fn:transform` runs an XSLT 4.0 stylesheet from the expression; its
  `stylesheet-location` and `source-location` are read as `fn:doc` reads
  files.
- `fn:civil-timezone` and the `$place` argument of `fn:format-dateTime`,
  `fn:format-date` and `fn:format-time` read the timezone database in
  `/usr/share/zoneinfo`: an IANA zone name such as `Europe/Paris`, or a
  country code such as `us` for `[ZN]`. Without it, only `UTC` is known.
- UCA collation URIs (`http://www.w3.org/2013/collation/UCA?...`) order
  strings by the Unicode Collation Algorithm 16.0 with the CLDR root
  collation, which sxml carries inside, with the parameters `strength`,
  `alternate`, `maxVariable`, `backwards`, `caseLevel`, `caseFirst`,
  `numeric`, `reorder` (`reorder=Grek,digit`) and `fallback`, and `lang`
  with the CLDR collations sxml carries for en, de, fr, it, es and nl and
  their regions (`lang=es`, `lang=de-u-co-phonebk`, `lang=fr-CA`,
  `lang=en-US-POSIX`). Other languages are the root order (with
  `fallback=no`, `err:FOCH0002`). `xsl:sort lang="es"` uses the same.
- The `$language` of `fn:format-date`, `fn:format-time` and
  `fn:format-dateTime` names months, days, eras and `am`/`pm` in en, de,
  fr, it, es and nl and their regions (`de-AT` has "Jänner"), from the
  CLDR data sxml carries inside, and `$calendar` may be `BE`, `JE`
  (Japanese eras), `OS` (Julian) or `AH` (tabular Islamic) besides `AD`
  and `ISO`. `fn:format-integer` with a `$language` and `xsl:number` with
  `lang` write words and ordinals by CLDR's spell-out rules
  (`format-integer(1, 'Ww;o(-er)', 'de')` is "Erster", and a rule set may
  be named, as `'w;o(%spellout-ordinal-feminine)'`). Other languages are
  English, dates after `[Language: en]`; other calendars are AD after
  `[Calendar: AD]`.
- The `--context-item` document's document URI and base URI are the
  file URI of FILE (none for standard input).
- A collection URI names a directory. By default `collection("docs")`
  returns its XML documents in path order, and `uri-collection("docs")`
  returns their URIs. `--collection=DIR` sets the default directory.
  In the options map, `recursive` includes subdirectories and `match`
  with `match-flags` filters absolute URIs before members are opened.
  Both functions accept `form: "directory"` and cache stable results
  within an evaluation by default. Set `stable: false()` to allow a new
  directory listing.
- `collection` uses the member's media type or filename extension to
  select a reader. Set `file-extensions` to override media types and
  pass reader options through `xml-options`, `json-options`,
  `text-options`, `html-options`, or `csv-options`. Set
  `ignore-errors: true()` to skip unreadable or malformed members.
  The URI parameters `select=GLOB`, `recurse=yes|no`, and
  `on-error=ignore|fail` still work. Explicit options for recursion
  and error handling take precedence.
- `fn:trace` and `fn:message` write to standard error, one line for each
  call: the label and `: ` when there is one, then the value in the
  adaptive method.
- An EXPRESSION that starts with `-` must come after `--`.
- The expression is compiled before the `--context-item` document is
  parsed, so that it decides whether the document keeps its locations.
- An error is reported on standard error as
  `expression:LINE:COLUMN: err:CODE: description`. When the error's value
  (the third argument of `fn:error`) holds a node whose document kept its
  locations, a second line names it: `FILE:LINE:COLUMN: the node the
  error names`.

Exit status: 0 on success; 1 for a static, type or dynamic error
(serialization errors included) or a context document that is not
well-formed; 2 for a bad option; 3 when a file cannot be read or written
(also an `--output` FILE that exists without `--force`); 4 when a limit is
exceeded.

```console
$ sxml xpath '1 to 3'
1
2
3
$ sxml xpath --context-item=books.xml 'sum(//price ! xs:decimal(.))'
257.5
$ sxml xpath --context-item=books.xml --method=xml '//book[1]/title'
<title>Godel, Escher, Bach</title>
$ sxml xpath --param=n=5 'xs:integer($n) * 2'
10
$ sxml xpath --method=json 'map { "a": [1, 2] }'
{"a":[1,2]}
$ sxml xpath -- '-1 + 3'
2
$ echo '<p>hi</p>' | sxml xpath --context-item=- 'string(/p)'
"hi"
$ sxml xpath '1 div 0'
expression:1:1: err:FOAR0001: division by zero (F&O 4.0, op:numeric-divide, op:numeric-integer-divide, op:numeric-mod)
$ sxml xpath 'html-doc("shop.html")//*:tr ! string-join(*:td ! normalize-space(), ": ")'
"Tea: 3.50"
"Coffee: 4.20"
$ sxml xpath --method=xml 'invisible-xml(unparsed-text("date.ixml"))("20 October 2026")'
<date><day>20</day><month>October</month><year>2026</year></date>
$ sxml xpath "format-date(xs:date('2026-10-20'), '[FNn], [D]. [MNn] [Y]', 'de', (), ())"
"Dienstag, 20. Oktober 2026"
$ sxml xpath "bin:hex('CAFE') => bin:to-octets()"
202
254
$ sxml xpath --allow-file-access "file:exists('books.xml'), file:size('books.xml')"
true()
306
$ sxml xpath "file:exists('books.xml')"
expression:1:1: err:XPST0017: no function with this name and arity is known
$ sxml xpath --context-item=books.xml --method=csv '(["title", "year"], //book ! [string(title), string(@year)])'
title,year
"Godel, Escher, Bach",1979
The Art of Computer Programming,1968
Structure and Interpretation of Computer Programs,1986
$ sxml xpath --context-item=books.xml --output=titles.txt '//title/string()'
$ cat titles.txt
"Godel, Escher, Bach"
"The Art of Computer Programming"
"Structure and Interpretation of Computer Programs"
$ sxml xpath --output=titles.txt '1'
sxml xpath: 'titles.txt' exists; give --force to replace it
```

## sxml xquery

Run an XQuery 4.0 query.

```
sxml xquery [--context-item=FILE] [--expression=TEXT] [--param=NAME=VALUE]... [--method=METHOD] [--locations=WHEN] [--input-format=FORMAT] [--direct-xml] [EXI OPTIONS] [--allow-file-access] [--collection=DIR] [--allow-put] [--code-language=LIBRARY]... [--output=FILE] [--force] [QUERY-FILE]
```

`sxml xquery` runs the XQuery 4.0 main module in QUERY-FILE, or the query
that `--expression` gives, and writes the result to standard output. Give
exactly one of the two. The output declarations of the query control the
serialization. The default method is xml.

| Option | Description |
| --- | --- |
| `--context-item=FILE` | Parse FILE and make it the context item |
| `--expression=TEXT` | The query text, instead of QUERY-FILE |
| `--param=NAME=VALUE` | Bind the external variable `$NAME`, if the query declares it, to `xs:untypedAtomic(VALUE)`. Repeatable. |
| `--preserve-cdata` | Keep source CDATA sections in XML results. Updating queries do this by default. |
| `--method=METHOD` | Replace the serialization method of the query: `adaptive`, `xml`, `xhtml`, `html`, `text`, `json` or `csv` |
| `--locations=WHEN` | Source locations of the documents read, as for [sxml xpath](#sxml-xpath); `automatic` also keeps them for a query that imports a schema |
| `--input-format=FORMAT` | Format of the `--context-item` document, as for [sxml xpath](#sxml-xpath) |
| `--direct-xml` | Scan XML context-item content directly into the tree builder. The reader is experimental. The document header and DTD declarations use the existing parser. |
| `--allow-file-access` | Let the query read and write files with the EXPath File functions, as for [sxml xpath](#sxml-xpath) |
| `--collection=DIR` | Make the XML files of DIR the default collection, as for [sxml xpath](#sxml-xpath) |
| `--allow-put` | Let `fn:put` write the documents it stores to local files |
| `--code-language=LIBRARY` | Load a tree-sitter grammar for `tree-sitter:parse`, as for [sxml xpath](#sxml-xpath). Repeatable. |
| `--output=FILE`, `-o FILE` | Write the result to FILE instead of standard output |
| `--force` | Let `--output` and `fn:put` replace files that exist |

- `import module ... at` reads library modules from local files, relative
  to the working directory. `import schema ... at` reads schema documents
  in the same way, so `validate` expressions and schema types are
  available.
- `fn:doc` and the other resource functions read local files; as for
  [sxml xpath](#sxml-xpath), the static base URI is the working
  directory's file URI, so `unparsed-text("notes.txt")` reads a file there.
- An updating query (the XQuery Update Facility 3.0: insert, delete,
  replace, rename, updating functions) writes the context item's document
  as its updates left it, in place of its value, which is empty. The file
  itself is unchanged unless explicitly overwritten. XML output
  of an updating query keeps source CDATA section boundaries in text that
  survives the edit. Use `--preserve-cdata` to request the same behavior
  for a non-updating query, including copy-modify and transform-with.
- XQuery Full Text 3.0 is part of the language: `contains text` with
  `ftand`, `ftor`, `ftnot`, phrases, distances, windows, wildcards,
  stemming (Snowball stemmers for en, de, fr, it, es and nl, chosen by
  `using language`), and stop word lists and thesauri by URI, which are
  read as local files.
- `fn:put($node, $uri)` stores a document only with `--allow-put`: sxml
  serializes the node, with the parameters of fn:put's third argument, to
  the local file that `$uri` names. A relative `$uri` is a file in the
  working directory; a URI with another scheme than `file:` is an error
  (exit 3). With default parameters, the XML file keeps source CDATA sections.
  Use `--preserve-cdata` to keep them when supplying compatible parameters,
  such as indentation. Canonical XML always writes ordinary character data.
  Without `--allow-put`, fn:put raises `err:FOUP0002`.
- Files are written only when the whole query succeeds: the `--output`
  file and every fn:put file, or none of them.
- An error is reported on standard error as
  `QUERY-FILE:LINE:COLUMN: err:CODE: description`, or with `expression`
  in place of QUERY-FILE for `--expression`. An error in a library
  module, static or dynamic, names the file of that module. A node in
  the error's value is named as for [sxml xpath](#sxml-xpath).
- `fn:trace`, `fn:message`, `fn:collection` and the `--context-item`
  document behave as for [sxml xpath](#sxml-xpath).

Exit status: as for [sxml xpath](#sxml-xpath).

```console
$ sxml xquery --context-item=books.xml titles.xq
<titles><title year="1968">The Art of Computer Programming</title><title year="1979">Godel, Escher, Bach</title><title year="1986">Structure and Interpretation of Computer Programs</title></titles>
$ sxml xquery --expression='for $i in 1 to 3 return <i>{$i}</i>'
<i>1</i><i>2</i><i>3</i>
$ sxml xquery --context-item=books.xml --method=text --expression='string-join(//title, "; ")'
Godel, Escher, Bach; The Art of Computer Programming; Structure and Interpretation of Computer Programs
$ sxml xquery --param=n=5 --expression='declare variable $n external; $n * 2'
10
$ sxml xquery --context-item=books.xml --method=text --expression='copy $b := //book[1] modify replace value of node $b/title with "TAOCP" return string($b/title)'
TAOCP
$ sxml xquery --context-item=books.xml --expression='import schema default element namespace "" at "books.xsd"; (validate { /books })//book[1]/@year instance of attribute(*, xs:gYear)'
true
$ sxml xquery --context-item=reviews.xml --method=adaptive --expression='//review[. contains text "parse" using stemming]/@id/string()'
"2"
$ sxml xquery --allow-file-access --method=text --expression='file:write-text-lines("notes.txt", ("one", "two")), file:read-text-lines("notes.txt")[2]'
two
$ sxml xquery --context-item=books.xml --method=csv --expression='//book ! [string(title), number(price)]'
"Godel, Escher, Bach",22.5
The Art of Computer Programming,180
Structure and Interpretation of Computer Programs,55
$ sxml xquery --allow-put --context-item=books.xml --expression='put(//book[1], "first.xml")' > /dev/null
$ cat first.xml
<book year="1979"><title>Godel, Escher, Bach</title><price>22.50</price></book>
$ sxml xquery --allow-put --context-item=books.xml --expression='put(//book[1], "first.xml")' > /dev/null
sxml xquery: 'first.xml' exists; give --force to replace it
$ sxml xquery --context-item=books.xml --expression='put(., "copy.xml")'
expression: err:FOUP0002: fn:put has no location to store at: the host's update sink takes no documents (XQuery Update Facility 3.0, 6.1)
```

## sxml transform

Transform a document with an XSLT 4.0 stylesheet.

```
sxml transform [--initial-mode=NAME] [--initial-template=NAME] [--method=METHOD] [--param=NAME=VALUE]... [--result-directory=DIR] [--collection=DIR] [--code-language=LIBRARY]... [--locations=WHEN] [--input-format=FORMAT] [EXI OPTIONS] [--direct-xml] [--output=FILE] [--force] STYLESHEET [INPUT]
```

`sxml transform` compiles the XSLT 4.0 stylesheet STYLESHEET and runs one
transformation.

- With INPUT, the document becomes the global context item. The
  transformation applies templates to it in the default mode, or in the
  mode that `--initial-mode` names. With `--initial-template`, it calls
  that template instead, with INPUT as the context item.
- Without INPUT, it calls the template that `--initial-template` names,
  or else `xsl:initial-template`, without a context item.
- When templates are applied to an INPUT file in a mode that is declared
  `streamable="yes"` and whose template rules are all
  guaranteed-streamable, INPUT is streamed: it is read as it is parsed
  and never built as one tree (XSLT 4.0, 2.4.3 and 18), so memory stays
  flat however large INPUT is. Accumulators are computed while streaming,
  except one whose end rule has `capture="yes"`: a stylesheet that reads
  such an accumulator builds the tree. A streamed INPUT is not the global
  context item (2.4.2): a global variable that reads the context item
  fails with XPDY0002. Standard input (`-`) is always built as a tree.

The principal result goes to standard output, or to the file that
`--output` names. The unnamed `xsl:output` of the stylesheet controls the
serialization. A final line feed is added when the result does not end
with one. An `xsl:result-document` without `href` is part of the
principal result. `xsl:message` output goes to standard error, one message
on each line, and so do `fn:trace` and `fn:message`, as for
[sxml xpath](#sxml-xpath).

Result documents with an `href` are written only with
`--result-directory=DIR`:

- DIR must be a directory that exists. Its file URI is the base output
  URI, so a relative `href` such as `books/1979.html` is the file
  `DIR/books/1979.html`. sxml makes the directories below DIR that the
  hrefs need.
- A result document whose URI is not a file below DIR (`../x.html`, an
  absolute URI elsewhere, another scheme) is an error, exit 3.
- Without the option, each result document with an `href` is reported on
  standard error and not written.

All files are written only when the transformation succeeds: the
`--output` file and every result document, or none of them. A file that
exists is replaced only with `--force`.

A stylesheet, or an element, with `version="1.0"` runs with XSLT 1.0
behaviour (XSLT 4.0, 3.8.1): its XPath expressions use XPath 1.0
compatibility mode, `xsl:value-of` and attribute value templates take the
first item, and an extension function without an implementation raises
XTDE1425 only when called.

| Option | Description |
| --- | --- |
| `--initial-mode=NAME` | The mode whose template rules process INPUT, instead of the default mode. Needs INPUT. Cannot be used with `--initial-template`. |
| `--initial-template=NAME` | The named template to call, instead of applying templates to INPUT |
| `--method=METHOD` | Replace the serialization method of the stylesheet: `adaptive`, `xml`, `xhtml`, `html`, `text`, `json` or `csv` |
| `--param=NAME=VALUE` | Bind the stylesheet parameter or static parameter `$NAME` to `xs:untypedAtomic(VALUE)`. Repeatable. |
| `--result-directory=DIR` | Write the result documents with an `href` into DIR, which must exist |
| `--collection=DIR` | Make the XML files of DIR the default collection, as for [sxml xpath](#sxml-xpath) |
| `--code-language=LIBRARY` | Load a tree-sitter grammar for `tree-sitter:parse`, as for [sxml xpath](#sxml-xpath). Repeatable. |
| `--locations=WHEN` | Source locations of INPUT and the documents read, as for [sxml xpath](#sxml-xpath); `automatic` also keeps them for a stylesheet that uses `xsl:evaluate` or imports a schema |
| `--input-format=FORMAT` | Format of INPUT: `xml` (default) or `exi`, an EXI stream read with the [EXI options](#exi-options) |
| `--direct-xml` | Use the experimental direct XML content reader for INPUT, including streamed XML sources |
| `--output=FILE`, `-o FILE` | Write the principal result to FILE instead of standard output |
| `--force` | Let `--output` and `--result-directory` replace files that exist |

- NAME is an NCName or `Q{uri}local`.
- Included and imported modules, schemas that `xsl:import-schema` names,
  and documents that `fn:doc` or `document()` reads are local files.
  Relative references resolve against the path of the stylesheet.
- `fn:collection` and `fn:uri-collection` read directories as for
  [sxml xpath](#sxml-xpath); a relative collection URI resolves against
  the stylesheet's path, `--collection=DIR` against the working
  directory.
- An error is reported on standard error as
  `STYLESHEET:LINE:COLUMN: err:CODE: description`, and a node in its
  value as for [sxml xpath](#sxml-xpath).

Exit status: 0 on success; 1 for a static, type or dynamic error
(`xsl:message terminate="yes"` included) or a STYLESHEET or INPUT that is
not well-formed; 2 for a bad option; 3 when a file cannot be read or
written (a result document outside DIR included); 4 when a limit is
exceeded.

```console
$ sxml transform list.xsl books.xml
<!DOCTYPE html>
<html>
  <body>
    <h1>Books</h1>
    <ul>
      <li>Godel, Escher, Bach (1979)</li>
      <li>Structure and Interpretation of Computer Programs (1986)</li>
      <li>The Art of Computer Programming (1968)</li>
    </ul>
  </body>
</html>
$ sxml transform --param='heading=Reading list' list.xsl books.xml | grep h1
    <h1>Reading list</h1>
$ sxml transform --method=xml list.xsl - < books.xml | head -2
<?xml version="1.0" encoding="UTF-8"?>
<html>
$ sxml transform hello.xsl
Hello from XSLT 4.0
$ sxml transform total.xsl orders.xml
222.06
$ sxml transform --initial-template=main hello.xsl
hello.xsl: err:XTDE0040: the stylesheet has no template of the initial template's name (XSLT 4.0, 2.4.4)
$ sxml transform chapters.xsl books.xml
sxml transform: result document 'books/1979.html' not written; give --result-directory
sxml transform: result document 'books/1968.html' not written; give --result-directory
sxml transform: result document 'books/1986.html' not written; give --result-directory
<ul>
  <li><a href="books/1979.html">Godel, Escher, Bach</a></li>
  <li><a href="books/1968.html">The Art of Computer Programming</a></li>
  <li><a href="books/1986.html">Structure and Interpretation of Computer Programs</a></li>
</ul>
$ mkdir site
$ sxml transform --result-directory=site --output=site/index.html chapters.xsl books.xml
$ find site -type f | sort
site/books/1968.html
site/books/1979.html
site/books/1986.html
site/index.html
$ cat site/books/1979.html
<h1>Godel, Escher, Bach</h1>
$ sxml transform --result-directory=site --output=site/index.html chapters.xsl books.xml
sxml transform: 'site/index.html' exists; give --force to replace it
```

## sxml serialize

Parse an XML document and write it again.

```
sxml serialize [--indent] [--method=METHOD] [--output=FILE] [--force] FILE
```

`sxml serialize` parses FILE and writes the document to standard output
with a Serialization 4.0 method and the default parameters of that
method. A FILE that is not well-formed is reported on standard error as
`FILE:LINE:COLUMN: message`.

| Option | Description |
| --- | --- |
| `--indent` | Indent the output |
| `--preserve-cdata` | Keep source CDATA sections in XML output. |
| `--method=METHOD` | Serialization method: `xml` (default), `adaptive`, `xhtml`, `html`, `text`, `json` or `csv` |
| `--output=FILE`, `-o FILE` | Write the document to FILE instead of standard output |
| `--force` | Let `--output` replace a file that exists, FILE itself included |

Exit status: 0 on success; 1 when FILE is not well-formed or cannot be
serialized; 3 when a file cannot be read or written.

```console
$ echo '<a><b>1</b><b>2</b></a>' | sxml serialize --indent -
<a>
  <b>1</b>
  <b>2</b>
</a>
$ sxml serialize --method=html page.xml
<!DOCTYPE html><html><head><meta charset="UTF-8"><title>Hi</title></head><body><p>One<br>two</p></body></html>
$ sxml serialize --indent --output=page-indented.xml page.xml
$ head -3 page-indented.xml
<html>
  <head>
    <title>Hi</title>
```

## sxml encode

Write an XML document as an EXI stream.

```
sxml encode [EXI OPTIONS] [--include-cookie] [--include-options] [--include-schema-id] [--canonical] [--omit-options-document] [--utc-time] [--self-contained-element=NAME]... [--output=FILE] [--force] INPUT
```

`sxml encode` parses INPUT as XML and writes it as an EXI 1.0 stream
(Efficient XML Interchange, W3C Recommendation 11 February 2014) to
standard output: bytes, with no line feed after them. The [EXI
options](#exi-options) say what the stream keeps and how it is laid out.
A decoder needs the options the stream was written with: give it the same
flags, or write them into the stream's header with `--include-options`.

| Option | Description |
| --- | --- |
| EXI options | As in [EXI options](#exi-options) |
| `--include-cookie` | Begin the stream with the EXI cookie `$EXI` |
| `--include-options` | Write the EXI options into the stream's header, so that a decoder needs no flags |
| `--include-schema-id` | Write the schemaId into the header's options |
| `--canonical` | Write Canonical EXI (W3C Recommendation 2018): one stream for one document and one set of options |
| `--omit-options-document` | Canonical EXI without the options document in the header |
| `--utc-time` | Canonical EXI with its date-times in UTC |
| `--self-contained-element=NAME` | Write each element NAME (an NCName or `Q{uri}local`; repeatable) self-contained, readable on its own; with `--self-contained` |
| `--output=FILE`, `-o FILE` | Write the stream to FILE instead of standard output |
| `--force` | Let `--output` replace a file that exists |

Exit status: 0 on success; 1 when INPUT is not well-formed or the options
cannot represent it; 2 for a bad option value; 3 when a file cannot be
read or written.

```console
$ sxml encode --output=books.exi books.xml
$ sxml encode --alignment=compression --preserve=comments,prefixes --output=books.deflate.exi books.xml
```

## sxml decode

Write an EXI stream as an XML document.

```
sxml decode [EXI OPTIONS] [--output=FILE] [--force] INPUT
```

`sxml decode` reads INPUT as an EXI 1.0 stream and writes the document to
standard output as XML text, by the `xml` method with its default
parameters (no XML declaration), and a line feed. A stream whose header
carries its options is read with them; one that does not is read with
the [EXI options](#exi-options) the flags give, the same as its encoder
was given. Without `--preserve=prefixes` the stream has no prefixes, and
the decoder makes them up: `ns0`, `ns1`, ...

A stream that is not EXI, or not one EXI 1.0 allows, is reported on
standard error as `INPUT: byte N: message`; a stream sxml cannot read
(a schemaId it cannot find, an entity reference) as `INPUT: message`.

| Option | Description |
| --- | --- |
| EXI options | As in [EXI options](#exi-options) |
| `--output=FILE`, `-o FILE` | Write the document to FILE instead of standard output |
| `--force` | Let `--output` replace a file that exists |

Exit status: 0 on success; 1 when INPUT is not an EXI stream sxml can
read; 2 for a bad option value; 3 when a file cannot be read or written.

```console
$ sxml decode books.exi | head -2
<books>
  <book year="1979"><title>Godel, Escher, Bach</title><price>22.50</price></book>
$ sxml xpath --input-format=exi --context-item=books.exi 'count(//book)'
3
$ sxml decode books.xml
books.xml: byte 0: no EXI distinguishing bits
```

### EXI options

`sxml encode`, `sxml decode`, and `sxml xpath`, `sxml xquery` and `sxml
transform` with `--input-format=exi` take the options of EXI 1.0,
section 5.4. A decoder uses them only for a stream whose header carries
no options.

| Option | Description |
| --- | --- |
| `--alignment=ALIGNMENT` | `bit-packed` (default), `byte-alignment`, `pre-compression` (values grouped by name) or `compression` (the groups compressed with DEFLATE) |
| `--preserve=LIST` | What the stream keeps besides elements, attributes and text: a comma-separated list of `comments`, `pis`, `dtd`, `prefixes` and `lexical-values` |
| `--fragment` | The stream is a fragment: elements, comments and processing instructions with no document around them |
| `--strict` | Strict schema-informed grammars (with `--schema`) |
| `--self-contained` | The stream may hold self-contained elements (EXI's selfContained option) |
| `--block-size=N` | Values per compression block, 1 or more (default 1,000,000) |
| `--value-max-length=N` | Longest value kept in the string table (default unbounded) |
| `--value-partition-capacity=N` | Most values in the string table (default unbounded) |
| `--schema=FILE` | The XSD of the stream's schema-informed grammars (not built yet: a stream encoded or decoded with one fails with exit status 1) |

A value that is not one of these is a usage error (exit status 2).

## sxml check

Check that XML documents are well-formed.

```
sxml check [--direct-xml] [--external-entities] [--validate-dtd] [--format=FORMAT] FILE...
```

`sxml check` checks that each FILE is a well-formed XML 1.0 or XML 1.1
document, by the version its XML declaration names, that also conforms to
Namespaces in XML. The supported encodings are UTF-8, UTF-16, ISO-8859-1
and US-ASCII. The external DTD subset and external
entities are read only with `--external-entities`.

When every FILE is well-formed, `sxml check` writes nothing. Each problem
is reported on standard error as `FILE:LINE:COLUMN: message`.

| Option | Description |
| --- | --- |
| `--direct-xml` | Use the experimental direct XML content reader |
| `--external-entities` | Read the external DTD subset and external entities as local files |
| `--validate-dtd` | Also check that each FILE is valid against its DTD |
| `--format=FORMAT` | Report format: `text` (default) or `json` |

Each flag does one thing:

- `--external-entities` reads the external DTD subset, external parameter
  entities and external parsed entities. A system identifier is resolved
  against the file that declares it (for standard input, against the
  working directory), and only local files are read. Without the flag,
  nothing outside FILE is read, and references to external entities are
  skipped (XML 1.0, section 4.4.3).
- `--validate-dtd` also checks that each FILE is valid against its DTD
  (XML 1.0, section 5.1), and reports the first validity error of each
  FILE as `FILE:LINE:COLUMN: CODE: message`. CODE is the XSD constraint
  that sxml checks the declarations with (`cvc-...`), or `xml-validity`
  for the constraints of XML 1.0 itself. A FILE without a document type
  declaration is not valid. The flag reads no external entity: give
  `--external-entities` too when the DTD is in an external subset.

With `--format=json`, one JSON object on standard output lists each FILE
with its `status`: `well-formed`, `not-well-formed`, `unreadable` or
`failed`; with `--validate-dtd`, `valid` and `invalid` take the place of
`well-formed`. A file that is not well-formed also has `line`, `column`,
`byte_offset` and `message`; an invalid file has `code` too. Later
versions can add fields to this object. Existing fields do not change.

Exit status: 0 when every FILE is well-formed (with `--validate-dtd`,
valid); 1 when a FILE is not; 3 when a FILE cannot be read; 4 when a
limit is exceeded (entity expansion beyond 4 MiB).

```console
$ sxml check books.xml
$ echo '<a><b/></a' > broken.xml
$ sxml check broken.xml
broken.xml:1:8: not well-formed: the text does not match the XML 1.0 grammar here (XML 1.0, section 2.1)
$ sxml check --format=json books.xml broken.xml
{"files":[{"file":"books.xml","status":"well-formed"},{"file":"broken.xml","status":"not-well-formed","line":1,"column":8,"byte_offset":7,"message":"not well-formed: the text does not match the XML 1.0 grammar here (XML 1.0, section 2.1)"}]}
$ sxml check missing.xml
sxml check: cannot read 'missing.xml'
$ printf '<?xml version="1.1"?>\n<a>&#1;</a>\n' > control.xml
$ sxml check control.xml
$ sed 's/1.1/1.0/' control.xml | sxml check -
-:2:4: WFC: Legal Character: a character reference must denote a character (XML 1.0, section 4.1)
```

With a DTD (the files of `tests/cli/input/dtd/`): `article.xml` names the
external subset `article.dtd`, which declares the external entity
`chapter.ent`; `broken-entity.xml` refers to an entity that is not
well-formed; `invalid.xml` has a second `title` that its DTD does not
allow.

```console
$ sxml check article.xml broken-entity.xml
$ sxml check --external-entities article.xml broken-entity.xml
broken-entity.xml:5:7: an external parsed entity referenced in content must match [78] extParsedEnt (XML 1.0, section 4.3.2)
$ sxml check --validate-dtd --external-entities article.xml invalid.xml
invalid.xml:6:28: cvc-complex-type.2.4: element 'title' is not allowed here; expected no element
$ sxml check --validate-dtd article.xml
article.xml:3:1: cvc-elt.1: no global declaration governs element 'article'
$ sxml check --validate-dtd --external-entities --format=json article.xml invalid.xml
{"files":[{"file":"article.xml","status":"valid"},{"file":"invalid.xml","status":"invalid","line":6,"column":28,"byte_offset":126,"code":"cvc-complex-type.2.4","message":"element 'title' is not allowed here; expected no element"}]}
```

## sxml validate

Validate XML documents against an XSD 1.1 schema, Schematron rules, or
both.

```
sxml validate [--schema=SCHEMA]... [--schematron=SCH] [--phase=PHASE] [--schematron-param=NAME=VALUE]... [--use-schema-location] [--mode=MODE] [--format=FORMAT] FILE...
```

`sxml validate` validates each FILE against the XSD 1.1 schema that the
SCHEMA documents make. The schema contains all of them, and each document
that they include, import, redefine or override. These are local files,
relative to the document that refers to them. Each FILE is parsed and
validated in one pass. `sxml validate` only checks: it writes no
document.

The schema is compiled first. Each error in it is reported on standard
error as `SCHEMA:LINE:COLUMN: CONSTRAINT: description`, where SCHEMA is
the document that has the error. For a SCHEMA that is not well-formed,
the location is where the parser stopped. When the schema has errors, no
FILE is read. A document that an `xs:include` or `xs:import` names but
that cannot be read is not an error by itself (XSD 1.1 Part 1, 4.2.3):
its components are missing, and `src-resolve` is reported where they are
used.

When every FILE is valid, `sxml validate` writes nothing. Each error in a
FILE is reported on standard error as
`FILE:LINE:COLUMN: CONSTRAINT: description`. All errors are reported, not
only the first. CONSTRAINT is the name that XSD 1.1 gives the rule that
failed, for example `cvc-complex-type.2.4` (XSD 1.1 Part 1, appendix C).
The description names the element or attribute, the value that is not
valid, and what was expected: the elements that the content model allows
there, the type, or the facet. After an element that the content model
does not allow (`cvc-complex-type.2.4`), the rest of its parent's content
is still checked: when the element is allowed further on, the elements
before it count as missing, otherwise it counts as extra and is skipped,
so one mistake gives one report and the later errors are found too. A
FILE that is not well-formed is reported
as `sxml check` reports it. A FILE is parsed in segments, so the
errors in its content before the place where it stops being well-formed
are reported too, before that place; in JSON, such a FILE has `errors`
besides its `line`, `column`, `byte_offset` and `message`.

| Option | Description |
| --- | --- |
| `--schema=SCHEMA` | An XSD schema document; `-` reads standard input. Repeatable: all of them make one schema. Required unless `--use-schema-location` or `--schematron` is given. |
| `--schematron=SCH` | A Schematron schema (ISO/IEC 19757-3:2025); `-` reads standard input. At most once. |
| `--phase=PHASE` | The Schematron phase: the id of a `phase`, `#ALL`, `#ANY` (each FILE takes the first phase whose `when` holds for it) or `#DEFAULT` (the schema's `defaultPhase`, the default). Needs `--schematron`. |
| `--schematron-param=NAME=VALUE` | The value of the Schematron schema parameter NAME, a query fragment put in place of its `param`'s value. Repeatable, one name once. Needs `--schematron`. |
| `--use-schema-location` | Also read the schema documents that each FILE's `xsi:schemaLocation` and `xsi:noNamespaceSchemaLocation` attributes name |
| `--mode=MODE` | `strict` (default): the schema must have a global declaration for the document element of each FILE. `lax`: a document element without a declaration is assessed laxly, and the validity of the FILE is "not known". |
| `--format=FORMAT` | Report format: `text` (default), `json`, or `svrl` (with `--schematron` and one FILE) |

- With `--mode=lax`, the elements and attributes that have a declaration
  are validated, wherever they are. A FILE whose validity is not known is
  reported on standard error as `FILE: validity not known: ...`, but it
  does not fail.
- Without `--use-schema-location`, `sxml validate` does not follow
  `xsi:schemaLocation` and `xsi:noNamespaceSchemaLocation` hints in a
  FILE: the schema is the one that `--schema` names (XSD 1.1 Part 1,
  4.3.2: a document does not choose the schema it is checked against).
- With `--use-schema-location`, each FILE is parsed once for its hints,
  wherever they are, and the documents they name are read as local
  files, relative to the FILE (for standard input, to the working
  directory), never from the network. They join the SCHEMA documents in
  the schema of that FILE, and then the FILE is validated. A hint for a
  namespace that the schema has already, from a SCHEMA or an earlier
  hint, is ignored, so hints add namespaces but never replace one. A
  hinted document that cannot be read is not an error: its elements are
  then undeclared. Errors in a hinted document are reported for the
  FILE, as `DOCUMENT:LINE:COLUMN: CONSTRAINT: description` (in JSON
  among the FILE's `errors`, with `document`), and make it invalid; a
  hinted document of another namespace than its hint's is
  `schema_reference`.
- Standard input is read at most once. `-` given two times, as a SCHEMA
  and a FILE or as two of either, is a usage error.

With `--schematron`, the Schematron schema SCH is compiled after the XSD
schema, with every document its `include` and `extends href` elements
name (local files, relative to the document that refers to them). Its
query binding is read ignoring case: `xslt`, `xslt2`, `xslt3`, `xslt4`,
`xpath`, `xpath2`, `xpath3`, `xpath31`, `xpath4` and no `queryBinding`
are read as XSLT 4.0 and XPath 4.0; any other binding is the error
`schematron:query-binding`. Each error is reported on standard error as
`SCH:LINE:COLUMN: CODE: description`, where SCH is the document that has
it and CODE is `schematron:` followed by the rule of the standard
(`syntax`, `include`, `reference`, `parameter`, `variable`,
`query-binding`) or the code of an XPath or XSLT error (`err:XPST0003`);
all of them, not only the first. Then no FILE is read. Three deviations
of real rule sets from the standard are read as their authors mean
them, each occurrence reported as `SCH:LINE:COLUMN: warning:
schematron:compatibility: description` with the clause it deviates
from: a parameter named twice in one pattern instance (the first value
is used), a pattern's `let` read by another pattern or outside patterns
(the first pattern's `let` of the name is read), and a rule's `let`
after its assertions (evaluated before them). Warnings do not change
the exit status.

The rules run over each FILE, parsed with its line numbers; with
`--schema`, over the validated copy of a FILE that is valid against the
XSD schema, so that typed values are compared as their types say (such a
copy keeps no line numbers: findings then give the node's path). Each
finding (a failed assert or a successful report) is reported on standard
error as `FILE:LINE:COLUMN: ID LEVEL: MESSAGE (SCH:LINE:COLUMN)`: FILE
is the document the finding is in (for a pattern with `documents`, the
document it names, by its path from the working directory, with its
lines); ID is the assertion's `id`, else `assert` or `report`; LEVEL its `severity`,
else its `flag`, else its `role`, left out when it has none;
SCH:LINE:COLUMN the assertion in the Schematron schema. A finding is an
error when its severity is `fatal` or `error`; without a severity, when
its role or a flag is `fatal` or `error`, or when it has neither role nor
flag. A FILE with an error finding is invalid; other findings are
reported but do not fail. A dynamic error in the rules, such as a test
that gives a sequence where one item is needed, is reported at its place
in SCH and makes the FILE invalid. With `--format=svrl`, the report of
the one FILE is an SVRL document (ISO/IEC 19757-3, annex D) on standard
output.

With `--format=json`, one JSON object on standard output gives the
`schema` (when there is one) with its `documents` and its `status`, the
`schematron` (when there is one), and lists each FILE in `files` with its
`status`:

- The status of the schema is `valid`, `invalid`, `unreadable` or
  `failed`. An invalid schema has `errors`, each with `document`, `code`
  (the constraint name), `line`, `column`, `byte_offset` and `message`,
  and `files` is empty.
- The `schematron` has its `document`, the `phase` compiled, the
  `edition` (its `schematronEdition`, any value, `null` without one) and
  its `status`; one that does not compile has `errors` as above, with
  `code` such as `schematron:syntax`, and `files` is empty. Its
  `warnings`, when there are any, have the fields of `errors`, with the
  code `schematron:compatibility`.
- With `--schematron`, each FILE has `findings` and the `phase` in force
  (under `#ANY`, the phase chosen for it). A finding has `kind`
  (`failed-assert` or `successful-report`), `id`, `role`, `flag`,
  `severity` (`null` when absent), `error` (true for an error finding),
  `message`, `document` (the document its node is in: the FILE, or, for
  a pattern with `documents` or a node a rule read with `doc`, that
  document's path from the working directory), `line`, `column` and
  `byte_offset` of its node in that document (when known), `path` (the node as `fn:path` gives it), `pattern`,
  `test`, `assertion` (`document`, `line`, `column`), `diagnostics`
  (`id`, `language`, `text`) and `properties` (`id`, `role`, `scheme`,
  `text`).
- The status of a FILE is `valid`, `invalid`, `not-known` (with
  `--mode=lax`), `not-well-formed`, `unreadable` or `failed`. An invalid
  FILE has `errors` as above, without `document`. A FILE that is not
  well-formed has `line`, `column`, `byte_offset` and `message`, as for
  `sxml check`.
- Later versions can add fields to this object. Existing fields do not
  change.

Exit status: 0 when every FILE is valid (or not known, with
`--mode=lax`) and none of its Schematron findings is an error; 1 when the
schema, the Schematron schema or a FILE is not valid (an unsupported
query binding included) or a FILE is not well-formed; 2 for a usage
error; 3 when a SCHEMA, the SCH or a FILE cannot be read; 4 when a limit
is exceeded or validation needs a feature that sxml does not have yet. 3
has priority over 4, and 4 over 1.

```console
$ sxml validate --schema=books.xsd books.xml
$ sxml validate --schema=books.xsd bad-books.xml
bad-books.xml:2:55: cvc-datatype-valid.1.2.1: element 'price' has the value 'cheap', which is not valid for type 'xs:decimal'
bad-books.xml:3:9: cvc-datatype-valid.1.2.1: attribute 'year' has the value 'soon', which is not valid for type 'xs:gYear'
bad-books.xml:3:21: cvc-complex-type.2.4: element 'price' is not allowed here; expected 'title'
$ sxml validate --schema=books.xsd --format=json books.xml
{"schema":{"documents":["books.xsd"],"status":"valid"},"files":[{"file":"books.xml","status":"valid"}]}
$ sxml validate --schema=books.xsd --format=json bad-books.xml
{"schema":{"documents":["books.xsd"],"status":"valid"},"files":[{"file":"bad-books.xml","status":"invalid","errors":[{"code":"cvc-datatype-valid.1.2.1","line":2,"column":55,"byte_offset":62,"message":"element 'price' has the value 'cheap', which is not valid for type 'xs:decimal'"},{"code":"cvc-datatype-valid.1.2.1","line":3,"column":9,"byte_offset":98,"message":"attribute 'year' has the value 'soon', which is not valid for type 'xs:gYear'"},{"code":"cvc-complex-type.2.4","line":3,"column":21,"byte_offset":110,"message":"element 'price' is not allowed here; expected 'title'"}]}]}
$ echo '<shelf><books/></shelf>' | sxml validate --schema=books.xsd --mode=lax -
-:1:8: cvc-complex-type.2.4: the content of element 'books' is incomplete; expected 'book'
$ echo '<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema"><xs:element name="books" type="catalog"/></xs:schema>' | sxml validate --schema=- books.xml
-:1:56: src-resolve: A QName value names no component of its kind: catalog
$ sxml validate --schema=books.xsd missing.xml
sxml validate: cannot read 'missing.xml'
```

With hints (the files of `tests/cli/input/xsd/`): `hinted-books.xml`
names `books.xsd` with `xsi:noNamespaceSchemaLocation`; `hinted-price.xml`
names `prices.xsd` for its namespace and has a price that is not a
number; `hinted-offers.xml` names `broken.xsd`, which has no target
namespace, for the namespace of prices.

```console
$ sxml validate --use-schema-location hinted-books.xml
$ sxml validate --use-schema-location hinted-price.xml
hinted-price.xml:1:1: cvc-datatype-valid.1.2.1: element 'p:price' has the value 'cheap', which is not valid for type 'xs:decimal'
$ sxml validate --use-schema-location hinted-offers.xml
broken.xsd: schema_reference: A schema document has another target namespace than the one it is referred to with: urn:example:prices
$ sxml validate --use-schema-location --schema=offers.xsd hinted-offers.xml
```

With Schematron rules (the files of `tests/cli/input/schematron/`):
`rules.sch` checks the lines and the total of an order; `bad-order.xml`
has a line of no items and too many items in all.

```console
$ sxml validate --schematron=rules.sch order.xml
$ sxml validate --schematron=rules.sch bad-order.xml
bad-order.xml:3:3: positive-quantity: A line orders at least one pen. (rules.sch:10:7)
bad-order.xml:4:3: large-quantity warning: Many paper: 120. (rules.sch:11:7)
bad-order.xml:2:1: total-limit error: At most 100 items in an order. (rules.sch:16:7)
$ sxml validate --schematron=rules.sch --phase=totals-only --schematron-param=limit=3 order.xml
order.xml:2:1: total-limit error: At most 3 items in an order. (rules.sch:16:7)
$ sxml validate --schematron=errors.sch order.xml
errors.sch:6:7: schematron:syntax: an element of the Schematron namespace that the grammar does not define (Annex A)
errors.sch:4:16: err:XTSE0340: the text is not a pattern (XSLT 4.0, 6.3.1)
errors.sch:5:30: err:XPST0003: The text is not valid XPath 4.0 syntax (XPath 4.0, Appendix A)
```


## sxml compile

Precompile an XPath 4.0 expression, XQuery 4.0 query, XSLT 4.0 stylesheet, or ISO Schematron schema into a portable bytecode image (`.sxmlc`), or disassemble an existing `.sxmlc` image.

```
sxml compile --language=LANGUAGE [--disassemble] [--format=FORMAT] [--output=FILE] [--force] [FILE]
```

| Option | Description |
| --- | --- |
| `-l`, `--language=LANGUAGE` | Source language: `xpath`, `xquery`, `xslt`, or `schematron` (inferred from file extension when omitted) |
| `--expression=TEXT` | Compile inline expression/query text instead of reading `FILE` |
| `--disassemble` | Disassemble a compiled `.sxmlc` image instead of writing bytecode |
| `--format=FORMAT` | `sxmlc` (default) or `c` when compiling; `text`, `json`, or `xml` when disassembling |
| `--symbol=NAME` | C identifier name for `--format=c` |
| `--param=NAME=VALUE` | Declare external variable (XPath) or static parameter (XSLT) |
| `-o`, `--output=FILE` | Write the compiled image or disassembly to `FILE` |
| `--force` | Replace an existing output file |

```console
$ sxml compile report.xq -o report.sxmlc
$ sxml compile --disassemble report.sxmlc --format=text
$ sxml xquery --compiled report.sxmlc --context-item=order.xml
```

## sxml bundle

Package precompiled XPath, XQuery, XSLT, and Schematron programs alongside XML/EXI, JSON, text, and binary data into a self-contained `.fast` application bundle, or inspect an existing `.fast` bundle's manifest.

```
sxml bundle [OPTIONS] [SOURCE]
sxml bundle inspect BUNDLE [--format=text|json|xml]
```

Pass a directory, a `fast.xml` manifest, or a single source file as `SOURCE`:

- **Directory with `fast.xml`:** reads bundle `name`, `base-uri`, `entrypoint`, `exi`, `compression`, and `<entry>` items from `fast.xml`. CLI flags override manifest values.
- **Directory without `fast.xml`:** recursively scans files (skipping dotfiles and `*.fast`), derives `name` from the directory name and `base-uri` as `fast://<name>/`, compiles programs to `.sxmlc`, stores `.xqm` modules as text, and picks `main.*`, `index.*`, or the single runnable program as the entrypoint.
- **Single source file:** packages that file as the sole entry and entrypoint, deriving `name` from its stem.
- **Default output:** writes `<name>.fast` (`--format=fast`), `<name>.c` (`--format=c|c-app`), or `<name>` (`--format=exe`) when `SOURCE` is given and `--output` is omitted (refuses to overwrite without `--force`).

| Option | Description |
| --- | --- |
| `--name=NAME` | Bundle name recorded in `fast.xml` |
| `--base-uri=URI` | Base URI for relative entry URIs (default: `fast://<name>/`) |
| `--entrypoint=URI` | Default entry URI executed by `sxml run` |
| `-l`, `--language=LANGUAGE` | Entrypoint language: `xpath`, `xquery`, `xslt`, or `schematron` |
| `-e`, `--entry=URI=FILE` | Add `FILE` at logical `URI` (repeatable; optional when `SOURCE` is given) |
| `--exi` | Pre-encode XML data entries as EXI |
| `--uncompressed` | Store entries uncompressed (for zero-copy `mmap` or C embedding) |
| `--executable` | Prepend `#!/usr/bin/env sxml` and mark the `.fast` file executable (`0755`) |
| `--format=FORMAT` | `fast` (default), `c`, `c-app`, `exe` when building; `text`, `json`, `xml` when inspecting |
| `--embed-sxml` | With `--format=c-app` or `--format=exe`, embed the full SXML engine, compilers, and `SXML_BE_SXML=1` CLI |
| `--sdk=DIR` | SXML SDK directory (`include/` and `lib/`) for `--format=exe` |
| `--cc=COMPILER` | C compiler for `--format=exe` (default: `$CC` or `cc`) |
| `-o`, `--output=FILE` | Output file path |
| `--force` | Replace an existing output file |

```console
$ sxml bundle app/
$ sxml bundle report.xq --executable
$ ./report.fast --param year=2026
$ sxml bundle app/ --format=exe -o dist/app
$ sxml bundle app/ --format=exe --embed-sxml -o dist/app-full
$ SXML_BE_SXML=1 ./dist/app-full xpath '1 + 1'
2
$ sxml bundle inspect app.fast --format=json
```

## sxml run

Execute an entrypoint inside a `.fast` application bundle directly from precompiled bytecode, with the bundle mounted as the processor's primary resource resolver (`fn:doc`, `fn:transform`, `fn:json-doc`, `fn:unparsed-text`, `fn:uri-collection`).

```
sxml run [--entry=URI] [--language=LANGUAGE] [--context-item=FILE] [--param=NAME=VALUE]... [--method=METHOD] [--output=FILE] [--force] BUNDLE [INPUT]
```

Passing a `.fast` file directly as the first argument to `sxml` (`sxml app.fast [INPUT]`) dispatches to `sxml run`, allowing `#!/usr/bin/env sxml` shebang bundles to run without `env -S`.

| Option | Description |
| --- | --- |
| `-e`, `--entry=URI` | Logical entry URI to run (defaults to the bundle's declared entrypoint) |
| `-l`, `--language=LANGUAGE` | Override entrypoint language: `xpath`, `xquery`, `xslt`, or `schematron` |
| `-c`, `--context-item=FILE` | XML input document bound as the context item |
| `--param=NAME=VALUE` | Bind external variable or stylesheet parameter `$NAME` to `xs:untypedAtomic(VALUE)` (repeatable) |
| `--method=METHOD` | Serialization method (`adaptive`, `xml`, `xhtml`, `html`, `text`, `json`, `csv`) |
| `-o`, `--output=FILE` | Write the result to `FILE` |
| `--force` | Replace an existing output file |

```console
$ sxml run app.fast
$ sxml run app.fast invoice.xml --param currency=EUR
$ sxml run --entry=fast://app/validate.sch app.fast invoice.xml
```

## sxml version

Print the sxml version.

```
sxml version [--format=FORMAT]
sxml --version
```

| Option | Description |
| --- | --- |
| `--format=FORMAT` | `text` (default) or `json` |

```console
$ sxml version
sxml 0.2.0
$ sxml version --format=json
{"name":"sxml","version":"0.2.0"}
```

## sxml help

Show help for sxml or for one command.

```
sxml help [COMMAND]
sxml --help
sxml COMMAND --help
```

Help goes to standard output, and the exit status is 0. The help of each
command has a usage line, a description, the options and examples.

```console
$ sxml help version
sxml version - Print the sxml version

Usage: sxml version [--format=FORMAT]

Prints the version of the sxml library, the same line as
'sxml --version'. With --format=json, prints one JSON object with
the fields "name" and "version".

Options:
  -h, --help           Show this help and exit
      --format=FORMAT  Output format (one of: text, json; default: text)

Examples:
  sxml version
  sxml version --format=json
```

A mistyped command or option is a usage error. `sxml` suggests the
nearest name, but does not run it:

```console
$ sxml chek books.xml
sxml: unknown command 'chek'; did you mean 'check'?
Usage: sxml [--version] COMMAND [ARGUMENT...]
Try 'sxml --help'.
$ sxml xpath --contxt-item=books.xml 1
sxml xpath: unknown option '--contxt-item'; did you mean '--context-item'?
Usage: sxml xpath [--context-item=FILE] [--param=NAME=VALUE]... [--method=METHOD] [--locations=WHEN] [--input-format=FORMAT] [--alignment=ALIGNMENT] [--preserve=LIST] [--fragment] [--strict] [--self-contained] [--block-size=N] [--value-max-length=N] [--value-partition-capacity=N] [--schema=FILE] [--allow-file-access] [--collection=DIR] [--code-language=LIBRARY]... [--output=FILE] [--force] EXPRESSION
Try 'sxml xpath --help'.
```

An option of another command is named as such:

```console
$ sxml xpath --expression=1
sxml xpath: unknown option '--expression'; it is an option of 'sxml xquery'
Usage: sxml xpath [--context-item=FILE] [--param=NAME=VALUE]... [--method=METHOD] [--locations=WHEN] [--input-format=FORMAT] [--alignment=ALIGNMENT] [--preserve=LIST] [--fragment] [--strict] [--self-contained] [--block-size=N] [--value-max-length=N] [--value-partition-capacity=N] [--schema=FILE] [--allow-file-access] [--collection=DIR] [--code-language=LIBRARY]... [--output=FILE] [--force] EXPRESSION
Try 'sxml xpath --help'.
```

## Exit codes

| Code | Meaning |
| --- | --- |
| 0 | Success |
| 1 | The operation failed: a document is not well-formed or not valid, a schema has errors, or a query or stylesheet raised a static, dynamic or type error |
| 2 | Usage error: unknown command or option, missing or extra operand, bad option value |
| 3 | Input or output error: a file cannot be read or written (or exists and `--force` is not given), or a write to standard output or standard error failed (closed pipe, full disk) |
| 4 | Internal error: out of memory, a limit was exceeded, a bug in sxml |
