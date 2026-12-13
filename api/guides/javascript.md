# Use SXML from JavaScript

Run the same C engine in Node.js or the browser through a TypeScript wrapper over WebAssembly.

## Install and run a query

```sh
npm install @tinyactors/sxml
```

[`load`](/reference/javascript/exports#api-load) resolves the packaged WebAssembly module and returns an [`Sxml`](/reference/javascript/sxml#api-sxml) instance. Use [`Sxml.createProcessor`](/reference/javascript/sxml#api-sxml-createprocessor), then [`Processor.parse`](/reference/javascript/processor#api-processor-parse) and [`Processor.compile`](/reference/javascript/processor#api-processor-compile). Run the resulting [`XPathExpression`](/reference/javascript/xpathexpression#api-xpathexpression) with different [`EvaluateOptions`](/reference/javascript/options#api-evaluateoptions).

```js
import { load } from '@tinyactors/sxml'

const sxml = await load()
const processor = sxml.createProcessor()

try {
  const document = processor.parse(
    '<jobs><job name="build" status="queued"/><job name="test" status="done"/></jobs>',
  )
  const query = processor.compile(
    'array { /jobs/job[@status = $state]/@name ! string() }',
    { variables: ['state'] },
  )
  const result = query.evaluate({ context: document, variables: { state: 'queued' } })
  try {
    console.log(result.serialize({ method: 'json' })) // ["build"]
  } finally {
    result.dispose()
    query.dispose()
    document.dispose()
  }
} finally {
  processor.dispose()
}
```

Use [`Value.serialize`](/reference/javascript/value#api-value-serialize) with the method requested by the caller. An adaptive string representation is useful for inspecting mixed XDM values, while `json` produces JSON from suitable XDM values. Keep values within the processor that made them. Dispose of values and compiled objects explicitly when their lifetime ends and dispose of the processor last.

## Node, a browser, or a worker

In Node.js 22.18 or newer, the default loader uses the package asset. In a browser, serve the Wasm asset with the `application/wasm` type.


For a minimal Vite project, create a directory and install the dependencies. Save the <a href="/api/examples/browser-quickstart.html" download>browser starter</a> as `index.html` in that directory.

```sh
npm init -y
npm install @tinyactors/sxml
npm install --save-dev vite
npx vite
```

Open the URL Vite prints. The page displays `build`.

```html
<!doctype html>
<html lang="en">
<meta charset="utf-8">
<title>SXML browser quickstart</title>
<pre id="result">Loading SXML…</pre>

<script type="module">
  import { load } from '@tinyactors/sxml'
  import wasm from '@tinyactors/sxml/sxml.wasm?url'

  const output = document.querySelector('#result')

  async function main() {
    const sxml = await load({ wasm })
    const processor = sxml.createProcessor()

    try {
      const input = processor.parse('<jobs><job name="build"/></jobs>')
      const result = processor.evaluate(
        '/jobs/job/@name ! string()', { context: input },
      )
      output.textContent = result.serialize({ method: 'text' })
      result.dispose()
      input.dispose()
    } finally {
      processor.dispose()
    }
  }

  main().catch(error => { output.textContent = error.message })
</script>
</html>
```

The `?url` suffix asks Vite to emit the package asset and pass its served URL to [`load`](/reference/javascript/exports#api-load). With another bundler, expose the packaged `@tinyactors/sxml/sxml.wasm` asset using the bundler’s URL mechanism or provide its served URL explicitly.


The normal evaluate and compile methods are synchronous once the module is loaded. Put costly jobs in a worker and post input, settings, and serialized output across the message boundary. Create the processor inside that worker. Keep the module warm across jobs when startup would dominate small evaluations.

Use [`Processor.value`](/reference/javascript/processor#api-processor-value) for structured JavaScript data. Plain objects become XDM maps, arrays become XDM arrays, a string becomes `xs:string`, and JavaScript numbers become `xs:double` through JSON conversion. An XML-looking string stays a string until parsing. For exact decimal or integer semantics, bind its lexical form as a string and cast in an expression.

## Choose a language or service

| Need | Entry point |
| --- | --- |
| Inspect a context tree and bind a few values | [`Processor.compile`](/reference/javascript/processor#api-processor-compile) or [`Processor.evaluate`](/reference/javascript/processor#api-processor-evaluate) |
| Filter, group, and sort records with FLWOR, or update a document | [`Processor.compileQuery`](/reference/javascript/processor#api-processor-compilequery) |
| Run reusable tree-to-tree or document-to-text templates | [`Processor.compileStylesheet`](/reference/javascript/processor#api-processor-compilestylesheet) |
| Validate XML against XSD 1.1 or ISO Schematron rules | [`Processor.compileSchema`](/reference/javascript/processor#api-processor-compileschema) · [`Processor.compileSchematron`](/reference/javascript/processor#api-processor-compileschematron) |
| Encode or decode compact EXI 1.0 binary XML | [`Processor.encodeExi`](/reference/javascript/processor#api-processor-encodeexi) · [`Processor.parseExi`](/reference/javascript/processor#api-processor-parseexi) |
| Open, build, mount, or execute `.fast` bundles and `.sxmlc` bytecode | [`Sxml.openBundle`](/reference/javascript/sxml#api-sxml-openbundle) · [`Processor.runBundle`](/reference/javascript/processor#api-processor-runbundle) · [`Processor.loadQuery`](/reference/javascript/processor#api-processor-loadquery) |
| Parse HTML, CSV, Invisible XML, or source code trees | Built-in XPath/XQuery functions ([`fn:parse-html`](/reference/fn/parse-html), [`fn:csv-to-xml`](/reference/fn/csv-to-xml), [`fn:invisible-xml`](/reference/fn/invisible-xml), [`tree-sitter:parse`](/reference/tree-sitter/parse)) |
| Work through input or output in chunks | [Streaming guide](/guide/streaming) |
| Load documents and language modules under application policy | [Host services](/guide/hosts) and [`Resolver`](/reference/javascript/exports#api-resolver) |
| Inspect a failure | [`SxmlError`](/reference/javascript/sxmlerror#api-sxmlerror) and [`SchemaError`](/reference/javascript/schemaerror#api-schemaerror) |

See the [complete JavaScript reference](/reference/javascript/) and its TypeScript downloads. The [binding recipes](/guide/javascript-recipes) show XQuery, XSLT, XSD, Schematron, EXI, and source-code calls in context.

## Worker integration contract

Initialize Wasm once per worker. Send operations as plain serializable messages with a request ID, expression and explicit input representation. Enforce an application input budget before copying to Wasm and a processor step limit after initialization. Send output and a sanitized diagnostic back with that request ID, then release transient handles. Terminating a worker is the host-level way to stop a synchronous call that cannot yield.
