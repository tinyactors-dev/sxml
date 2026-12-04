# Compiling the argument parser

From `spikes/applications/query-compile`, compile the [argument parser package](../../argv-example/application.xml) with the [XQuery and XSLT compiler](../compiler/README.md).

```sh
./sxml compile ../argv-example --target all --out build/argv-app
node --input-type=module -e 'import {run} from "./build/argv-app/app.mjs"; console.log(run(["-v","--jobs=04","two words"]));'
```

The input array preserves word boundaries. The C entry point and memory layout are declared in `build/argv-app/app.h` and `interface.json`. Run `make check-prototypes` for differential tests of the compiled package on C, JS and core Wasm.

## Historical WIT component experiment

The earlier reference application consists of the existing [manifest](../../argv-example/app.xml), [XQuery module](../../argv-example/args.xqm), [iXML grammar](../../argv-example/count.ixml), [XSLT projection](../../argv-example/result.xsl) and [result schema](../../argv-example/result.xsd). Its external value is a sequence of UTF-8 words excluding the program name. A space, newline or empty string inside a word belongs to that word. Operating-system input must satisfy the manifest's XML-character and length constraints.

## Run

From `spikes/applications/query-compile`, the existing build can be linked and run directly.

```sh
cc -std=c17 -O2 -Ibuild/argv argv/main.c build/argv/libargv.a -o build/argv/run
./build/argv/run -v --jobs=04 'two words' -- --draft
# {"tag":"ok","val":{"verbose":true,"jobs":4,"files":[3,5]}}
./build/argv/run --jobs 65
# {"tag":"err","val":{"code":"jobs-range","word":2,"offset":0}}
```

The example host borrows its command-line arguments for the call and releases the returned options with the generated WIT helper. Only the host needs libc. File positions are one-based indexes into the original vector. Positions in diagnostics carry a one-based word index and a zero-based byte offset.

## Rebuild and verify

Use the [frontend build instructions](../README.md) and wit-bindgen 0.46.0. Set `SXML` to a matching CLI. Native builds use `CC`, `AR` and `WIT_BINDGEN`. The optional component and JavaScript builds also use Zig, jco with wasm2js, and Node, as in the [boundary build](../../boundary-compile/README.md).

```sh
./compile-reference ../argv-example/app.xml --out build/argv --target native
python3 argv/test.py

./compile-reference ../argv-example/app.xml --out build/argv --target all
python3 argv/test.py --js
```

For the installed tools in this workspace, run the following before rebuilding.

```sh
source /tmp/sxml-boundary-env
export SXML=/tmp/sxml-qspec-build/apps/sxml
make frontend SXML_BUILD=/tmp/sxml-qspec-build
```

## From the query to a word loop

1. The [build-time bridge](ast.inc) imports the original module into a main query with an external `xs:string*` parameter and compiles it with SXML. It exposes the library's syntax tree for structural matching. This pass uses the AST after a successful static check. The document-membership experiment uses resolved IR.
2. The [module patterns](profile.xqm) and [scan rules](rules.xqm) describe the function shapes for which loop conversion and event fusion preserve the result. Holes capture source expressions. The [lowerer](lower.py) compiles the captured decision tree, including branch order, string tests, diagnostics and positive tail increments. It recognizes the complete split-or-attached operand idiom. For the numeric rejection predicate, comparisons to constants partition the decimal grammar's domain into intervals. The compiler checks that every accepted interval lies within the output type.
3. [config.xq](config.xq) invokes SXML at build time to parse the iXML grammar, recognize the projection stylesheet and specialize the static syntax values. It gets the spellings, decimal width, default and first/last policy from the actual application inputs. The result is a [schema-validated scanner plan](plan.xsd).
4. [emit-c.xsl](emit-c.xsl) turns that plan into a C loop with byte-span comparisons and accumulator updates. The C library materializes only the output file indexes. The original verbose, jobs and file elements disappear. The archive's only unresolved symbols after combining its members are `boundary_alloc` and `boundary_free`. The existing WIT backend can also produce a Wasm component and JavaScript through wasm2js.

The output directory contains the frontend tree, residual plan, compilable scanner source and headers. `--target all` adds `argv.wasm` and `js/argv.js`. The JS test disables WebAssembly before loading the module.

## What the experiment establishes

The differential test runs the original SXML pipeline and compares full options and diagnostics against the native host and, with `--js`, both the generated JS and the Wasm component via jco bindings. Its query-only edits insert a higher-priority branch that consumes two words, change the unknown-option prefix, and exclude both the upper bound and one interior value from the numeric range. Independent pipeline edits change the option spelling, grammar width and projection policy. It also checks a 20,000-word native call, allocator imports, an unsupported function, and a type-checked query that can return a value beyond the declared output schema.

This is a specialization profile in the scratch driver. It recognizes fixed module scaffolding, selected word predicates, event forms and tail calls. The iXML recognizer accepts one through nine ASCII decimal positions with optional trailing digits. The projection recognizer accepts two accumulator policies. The WIT adapter pins the existing result XSD by digest. Equivalent rewrites, including renaming some bindings, can fall outside this prototype. The shared abstractions with the membership example are static checking, explicit boundary types, a checked intermediate plan and residual native code. Each example still has its own recognizer.
