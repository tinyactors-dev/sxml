# Writing a function reference entry

The function reference on sxml.tinyactors.dev (`/reference/`) has one page
per function. `tools/reference/build.py` generates every page from the
specifications' function catalogs, the functions sxml registers and the
test-suite evidence. What it cannot generate is the developer prose: that
is one hand-written **entry** per function,

    website/reference/source/PREFIX/NAME.xml

for example `website/reference/source/fn/analyze-string.xml` for
`fn:analyze-string`. The golden entries to imitate are `fn/abs.xml` and
`fn/analyze-string.xml`; `exsl/node-set.xml` for an sxml extension.

## The reader

A developer who writes XPath, XQuery or XSLT with sxml and wants to know,
in under a minute: what the function does, when to reach for it, what a
call looks like, and what trips people up. The specification (linked from
every page) has the full rules; the entry does not repeat them.

## Format

```xml
<?xml version="1.0" encoding="UTF-8"?>
<function xmlns="urn:sxml:reference:entry" name="fn:abs">
  <summary>Returns the absolute value of a number, keeping its numeric type:
    an `xs:integer` stays an `xs:integer`.</summary>
  <usage>Use it for distances and differences where only the size matters,
    such as `abs($actual - $expected) le 0.01`.</usage>
  <example>
    <title>Integers and decimals keep their type</title>
    <expression>abs(-42), abs(3.5)</expression>
    <result>42, 3.5</result>
  </example>
  <example>
    <expression>abs("-1")</expression>
    <error code="XPTY0004"/>
  </example>
  <note>The empty sequence gives the empty sequence, so `abs(())` is `()`,
    not 0.</note>
  <see-also>fn:round fn:floor fn:ceiling</see-also>
</function>
```

The schema is `website/reference/source/entry.xsd`. Elements, in this
order:

| Element | How many | What |
|---|---|---|
| `summary` | 1 | One or two sentences, at most 400 characters: what the function does, in your own words. Lead with the verb ("Returns", "Splits", "Writes"). |
| `usage` | 0–2 | When to reach for it, or which neighbour to use instead. A paragraph each. |
| `example` | 1–5 | Runnable examples, simplest first (below). |
| `note` | 0–4 | Pitfalls, edge cases, sxml specifics: the empty sequence, errors, collations, performance. One short paragraph each. |
| `deviation` | 0–4 | Where sxml differs from the specification today (below). |
| `see-also` | 0–1 | Space-separated names of related functions, `prefix:name`, each one the reference has. |
| `extension` | sxml extensions only | `<extension title="EXSLT Common" url="https://exslt.org/exsl/"/>`: who defines a function no W3C or EXPath specification defines. |

Text is plain text with Markdown inline code in backticks: `` `xs:integer` ``.
No other markup, no links (use `see-also`), no `{{`.

### Examples

```xml
<example>
  <title>optional, a few words</title>
  <context><order><item price="3"/><item price="4"/></order></context>  <!-- optional, a document as the context item -->
  <variable name="input">"a,b,,c"</variable>                         <!-- optional, repeatable: XQuery expressions -->
  <expression>sum(//item/@price)</expression>
  <result>7</result>                                                  <!-- or <error code="FOAR0001"/> -->
</example>
```

- `expression` is XPath 4.0 (it runs as an XQuery 4.0 main module, so XQuery
  syntax works too). The default prefixes are bound: `fn`, `map`, `array`,
  `math`, `xs`, `bin`, `file`, `exsl`, `tree-sitter`, `exi`. Escape `<` and
  `&` as `&lt;` and `&amp;`, or wrap the text in `<![CDATA[ ... ]]>`.
- `result` is an XPath expression whose value must be `deep-equal` to the
  example's value (document nodes on either side are compared by their
  children). Write it as the value, not as the printed text: `"abc"`,
  `(1, 2)`, `{ "a": 1 }`, `<p>x</p>`, `xs:date("2026-01-01")`.
- `error code` is the local name of the error the expression must raise:
  `FOAR0001`, `XPTY0004`, `index-out-of-range` (for `bin:`).
- Examples run in an empty temporary directory with `--allow-file-access`,
  so `file:` examples may create and read files there.
  No network, no absolute paths, no time-dependent results
  (`current-dateTime()`, `random-number-generator()`: show a property of the
  result instead, such as `current-date() instance of xs:date`).
- The page shows the expression and **what sxml prints** for it (the
  adaptive serialization), taken from a real run, so choose examples whose
  printed form teaches something.

### Deviations

Where sxml does not do what the specification says, never write an example
that shows the wrong behaviour as if it were right, and never write a plain
note: a note goes stale silently when sxml is fixed. Write a `<deviation>`:
an example whose expected result is **what sxml does today**, with a
description of what the specification says instead.

```xml
<deviation>
  <expression>unix-dateTime(-1000)</expression>
  <error code="XPTY0004"/>
  <description>The specification declares `$value as xs:integer?` and makes a
    negative value an instant before 1970. sxml declares
    `xs:nonNegativeInteger?`, so a negative value raises a type error.</description>
</deviation>
```

The page shows it under "Where sxml differs from the specification". When
sxml is fixed, the check fails ("sxml no longer behaves as the <deviation>
says"), and whoever fixed sxml removes the deviation. Report every
deviation as a finding too.

## Workflow

1. Read the function's generated page (`website/reference/PREFIX/NAME.md`)
   and its section of the specification (the link on the page). Read the
   spec's rules; do not copy its summary.
2. Write the entry.
3. Check it:

       tools/reference/build.py entry fn:abs

   It validates the entry, runs every example with sxml, prints what sxml
   prints and the verdict, and lists problems. Fix until it reports none.
   An example that fails because sxml is wrong (not your example) is a
   finding: do not change the expected result to match sxml; leave the
   example out of the entry and report the case (expression, expected,
   what sxml gives).
4. When a batch of entries is done: `tools/reference/build.py build`, then
   commit the entries and the regenerated files together.

## Rules

- Your own words. The summary must not be the specification's summary
  (the tool prints it so that you can make sure).
- True of sxml. Every example runs; every claim about sxml's behaviour is
  one you checked with `sxml xpath` or `sxml xquery`.
- Short. A developer skims. Prefer one telling example to three similar
  ones.
- Never edit generated files (`website/reference/**/*.md`,
  `website/reference/sidebar.json`, `website/public/reference/functions.xml`,
  `website/reference/data/*`): `build.py` overwrites them.

## Mirrored XSD 1.1 Recommendations

Run `tools/reference/mirror-xsd.sh` from a checkout with the release CLI built,
or set `SXML` to another CLI path. The script fetches and verifies the pinned
W3C Recommendations and their figures. It uses `xsd-contents.xq` to extract
the site’s section index. Pass `--check` to compare the generated files with
the checked-in copies. Site builds read those copies directly.

Keep the original XHTML files byte-for-byte intact. The site displays them
in a sandboxed reader that handles local section and cross-specification
navigation and preserves the copyright and publication notices.

## XSD entries

Edit `xsd-structures.xml`, `xsd-datatypes.xml`, or `xsd-facets.xml` for an
entry's explanations and examples. Entries can supply a schema and XML
presets, or use `lexical` for text-only datatype examples. Composition
examples can include a `resource` whose file name matches the schema
location. Use `alternate` in place of `invalid` to show another valid input.

Run `tools/reference/build-xsd-reference.sh` with the release CLI built, or
set `SXML` to its path. The XQuery checks editorial coverage against the
checked-in Recommendations and extracts attributes, default values,
content models, facets, and section anchors. It generates Markdown and the
sidebar. Use `--check` to verify the checked-in output.

Run `npm run --prefix website check:xsd` after installing the site's
dependencies. It compiles every example and checks both preset outcomes
with the same sxml WebAssembly package that the browser uses.

## XPath and XSLT language entries

Edit `xpath-syntax.xml` for the XPath topics, `xslt-syntax.xml` for shared
stylesheet syntax, and `xslt-language.xml` for individual XSLT elements.
Supply an expected result for each runnable example. The examples can
use the orders document shared by the language guides.

With the release CLI built, run `tools/reference/build-language-reference.sh`
or set `SXML` to another CLI path. The generator checks operator spellings
and axes against the checked-in XPath grammar and matches the XSLT entries
against the vendored element catalog. It generates the Markdown pages and
sidebars and extracts XSLT attributes, defaults, parents, and child models.
Pass `--check` to verify the generated files. Run
`npm run --prefix website check:languages` after installing the site's
dependencies to verify the examples with the browser's WebAssembly package.
