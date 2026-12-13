# Package and run .fast bundles

Compile multi-language SXML applications—XQuery, XSLT, XPath, Schematron, and data files—into one portable .fast bundle, an executable script, or a standalone native binary.

## Package a directory or a single file

Most SXML applications combine several languages and reference data files: an XQuery entrypoint that loads XML or JSON documents, calls an XSLT stylesheet with [`fn:transform`](/reference/fn/transform), or validates records with Schematron. [CLI bundle](/reference/cli/bundle) compiles every program file to portable bytecode, optionally encodes XML data as EXI, and packages everything into a single `.fast` file.

Point [`sxml bundle`](/reference/cli/bundle) at a directory or a single source file:

```sh
sxml bundle orders/             # writes ./orders.fast
sxml bundle report.xq           # writes ./report.fast
sxml bundle orders/ --exi       # pre-encodes XML data entries as EXI
```

When the directory has no manifest, [`sxml bundle`](/reference/cli/bundle) scans files recursively (skipping dotfiles and `*.fast`), derives `fast://<name>/` as the base URI, stores `.xqm` library modules as text, and selects `main.*`, `index.*`, or the sole runnable program as the entrypoint. If a directory contains multiple runnable programs with no `main.*` or `index.*`, pass `--entrypoint=URI` or add a `fast.xml` manifest.

Run the bundle with [CLI run](/reference/cli/run) or pass the `.fast` file directly to `sxml`:

```sh
sxml run orders.fast --param currency=EUR
sxml orders.fast invoice.xml
sxml run --entry=fast://orders/validate.sch orders.fast invoice.xml
```

Inspect a bundle's metadata without loading its payloads:

```sh
sxml bundle inspect orders.fast
sxml bundle inspect orders.fast --format=json
```

## Declare an explicit manifest with fast.xml

Place a `fast.xml` file in the project directory (or pass its path directly to [`sxml bundle`](/reference/cli/bundle)) whenever you want explicit control over entry URIs, EXI encoding, compression, or the default entrypoint:

```xml
<bundle xmlns="urn:sxml:fast:1" version="1"
        name="orders" base-uri="fast://orders/" exi="true">
  <entrypoint uri="main.xq" language="xquery"/>
  <entries>
    <entry source="src/main.xq" uri="main.xq"/>
    <entry source="src/format.xsl" uri="format.xsl"/>
    <entry source="data/order.xml" uri="data/order.xml"/>
    <entry source="data/rates.json" uri="data/rates.json"/>
  </entries>
</bundle>
```

```sh
sxml bundle orders/
sxml bundle orders/fast.xml -o dist/orders.fast
```

CLI flags (`--name`, `--base-uri`, `--entrypoint`, `--exi`, `--uncompressed`, `--output`, `--force`) override values from `fast.xml`.

## Make a bundle directly executable

Choose between a portable executable `.fast` file and a native standalone executable:

| Mode | Command | Runtime dependency | Notes |
| --- | --- | --- | --- |
| Portable executable `.fast` | [`sxml bundle app/ --executable`](/reference/cli/bundle) | `sxml` on `PATH` | Prepends `#!/usr/bin/env sxml`, marks `0755`, still opens in every reader and binding |
| Minimal native binary | [`sxml bundle app/ --format=exe -o dist/app`](/reference/cli/bundle) | None (`libc` + `libm`) | Embeds precompiled bytecode and links only the VM plus required optional features |
| Full SXML native binary | [`sxml bundle app/ --format=exe --embed-sxml -o dist/app`](/reference/cli/bundle) | None | Embeds the full SXML engine, compilers, and CLI (`SXML_BE_SXML=1` runs the embedded `sxml` CLI) |

```sh
# Portable shebang bundle
sxml bundle report.xq --executable
./report.fast --param year=2026

# Standalone VM-only native binary
sxml bundle orders/ --format=exe -o dist/orders
./dist/orders invoice.xml

# Standalone app + embedded SXML CLI escape hatch
sxml bundle orders/ --format=exe --embed-sxml -o dist/orders-full
./dist/orders-full invoice.xml
SXML_BE_SXML=1 ./dist/orders-full xpath '1 + 1'
```

Use `--format=c-app` to emit the generated C source instead of invoking the system C compiler, or `--format=c` to emit only the embedded byte array.

## Run a .fast bundle from bindings and C

Every binding opens `.fast` bundles (including shebang-prefixed ones) directly from bytes and executes them through the shared host `runBundle` operation.

In JavaScript, pass raw `.fast` bytes or an opened [`Bundle`](/reference/javascript/bundle#api-bundle) to [`Processor.runBundle`](/reference/javascript/processor#api-processor-runbundle), or mount a [`Bundle`](/reference/javascript/bundle#api-bundle) persistently with [`Processor.mountBundle`](/reference/javascript/processor#api-processor-mountbundle):

```js
import { readFileSync } from 'node:fs';
import { load } from '@tinyactors/sxml';

const sxml = await load();
const processor = sxml.createProcessor();
const bytes = readFileSync('orders.fast');

// One-shot execution from raw bytes
const result = processor.runBundle(bytes, { variables: { currency: 'EUR' } });
console.log(result.serialize());
result.dispose();

// Or open once and reuse across many requests
const bundle = sxml.openBundle(bytes);
const second = processor.runBundle(bundle, {
  entryUri: 'fast://orders/format.xsl',
  context: processor.parse('<order id="9"/>'),
});
second.dispose();
bundle.dispose();
processor.dispose();
```

In Swift and Kotlin, [`Sxml.openBundle`](/reference/javascript/sxml#api-sxml-openbundle), [`Processor.runBundle`](/reference/javascript/processor#api-processor-runbundle), and [`Processor.mountBundle`](/reference/javascript/processor#api-processor-mountbundle) take the same byte array or opened bundle handle:

```swift
let bundle = try Sxml.openBundle(bytes)
let output = try processor.runBundle(bundle, variables: ["currency": "EUR"])
print(try output.serialize())
```

```kotlin
Sxml.openBundle(bytes).use { bundle ->
    processor.runBundle(bundle, variables = mapOf("currency" to "EUR")).use { output ->
        println(output.serialize())
    }
}
```

For single compiled programs without a multi-file archive, every binding also supports `.sxmlc` bytecode serialization (`save()` on [`XPathExpression`](/reference/javascript/xpathexpression#api-xpathexpression), [`XQuery`](/reference/javascript/xquery#api-xquery), [`Stylesheet`](/reference/javascript/stylesheet#api-stylesheet), or [`Schematron`](/reference/javascript/schematron#api-schematron), paired with [`Processor.loadExpression`](/reference/javascript/processor#api-processor-loadexpression), [`Processor.loadQuery`](/reference/javascript/processor#api-processor-loadquery), [`Processor.loadStylesheet`](/reference/javascript/processor#api-processor-loadstylesheet), and [`Processor.loadSchematron`](/reference/javascript/processor#api-processor-loadschematron)) and building `.fast` archives programmatically via [`Processor.writeBundle`](/reference/javascript/processor#api-processor-writebundle).

In C, open the bundle with [`sxml_bundle_open`](/reference/c/bundle#sxml_bundle_open), attach it as a resolver with [`sxml_bundle_resolver_create`](/reference/c/bundle#sxml_bundle_resolver_create), and load precompiled entries with [`sxml_xquery_query_load`](/reference/c/program#sxml_xquery_query_load), [`sxml_xslt_stylesheet_load`](/reference/c/program#sxml_xslt_stylesheet_load), [`sxml_xpath_expression_load`](/reference/c/program#sxml_xpath_expression_load), or [`sxml_schematron_load`](/reference/c/program#sxml_schematron_load). See the [bundle C API](/reference/c/bundle) and [program C API](/reference/c/program) references.

## Manifest and URI resolution contract

Every `.fast` file carries `fast.xml` (namespace `urn:sxml:fast:1`, `version="1"`) as its first entry so streaming readers ([`sxml_bundle_inspect`](/reference/c/bundle#sxml_bundle_inspect), [`Sxml.inspectBundle`](/reference/javascript/sxml#api-sxml-inspectbundle)) can inspect metadata and required optional features without decoding the rest of the bundle.

- Relative entry URIs resolve against `bundle/@base-uri` (conventionally `fast://<name>/`).
- Mounted bundles serve [`fn:doc`](/reference/fn/doc), [`fn:doc-available`](/reference/fn/doc-available), [`fn:json-doc`](/reference/fn/json-doc), [`fn:unparsed-text`](/reference/fn/unparsed-text), [`fn:uri-collection`](/reference/fn/uri-collection) (by URI prefix), XQuery module imports, and [`fn:transform`](/reference/fn/transform) stylesheets directly from the bundle, transparently loading precompiled bytecode and EXI entries.
- Opening an uncompressed bundle (`--uncompressed`) from a borrowed buffer preserves zero-copy entry views; leading POSIX `#!...\n` lines (up to 512 bytes) are skipped automatically without invalidating offsets.
