# Embed SXML in Swift

Add the Sxml Swift 6 package from GitHub Releases on macOS, iOS, and Linux with no CMake build step and no external package registry.

## Install from GitHub Releases

Swift releases are published directly on [GitHub Releases](https://github.com/tinyactors-dev/sxml/releases/tag/v0.7.1).

**macOS and iOS (Xcode and SwiftPM):** Download `sxml-swift-0.7.1-apple.zip`. It contains `Package.swift`, the Swift sources, the bundled UCA collation table, and a prebuilt `CSxmlHost.xcframework` covering macOS (`arm64` + `x86_64`), iOS (`arm64`), and iOS Simulator (`arm64` + `x86_64`).

```sh
curl -fsSLO https://github.com/tinyactors-dev/sxml/releases/download/v0.7.1/sxml-swift-0.7.1-apple.zip
unzip sxml-swift-0.7.1-apple.zip -d vendor
```

Add the unpacked folder to your `Package.swift` (or choose **Add Package Dependencies… → Add Local…** in Xcode):

```swift
dependencies: [
    .package(path: "vendor/sxml-swift-0.7.1-apple"),
]
```

If you manage your own Swift wrapper or want a remote binary target, each release also publishes standalone `CSxmlHost-0.7.1.xcframework.zip` together with its checksum in `CSxmlHost-0.7.1.xcframework.zip.sha256` and `SHA256SUMS`.

**Linux (SwiftPM):** Download `sxml-swift-0.7.1-x86_64-linux.tar.gz` (or `aarch64-linux`), which includes the merged `lib/libsxml_host.a`, headers, and a relocatable `lib/pkgconfig/sxml_host.pc`. Reference the GitHub repository in `Package.swift` and pass `PKG_CONFIG_PATH`:

```sh
curl -fsSLO https://github.com/tinyactors-dev/sxml/releases/download/v0.7.1/sxml-swift-0.7.1-x86_64-linux.tar.gz
tar -xzf sxml-swift-0.7.1-x86_64-linux.tar.gz -C vendor
PKG_CONFIG_PATH="$PWD/vendor/sxml-swift-0.7.1-x86_64-linux/lib/pkgconfig" swift build
```

```swift
dependencies: [
    .package(url: "https://github.com/tinyactors-dev/sxml.git", from: "0.7.1"),
]
```

## Parse a document and evaluate XPath

Create a [`Processor`](/reference/swift/processor#api-processor), parse XML from a `String` or `[UInt8]`, compile an XPath expression once, and evaluate it with named parameters. Memory is managed by ARC: every value, expression, query, stylesheet, and schema retains its processor until released.

```swift
import Sxml

let processor = try Processor()
let jobs = try processor.parse("<jobs><job status='queued'/><job status='done'/></jobs>")
let expression = try processor.compile("count(/jobs/job[@status = $state])", variables: ["state"])
let count = try expression.evaluate(context: jobs, variables: ["state": "queued"])
print("Queued jobs: \(try count.serialize(["method": "text"]))")
```

The example prints `Queued jobs: 1`.

## Languages, values, and bundles

Pass Swift strings, numbers, arrays, and dictionaries into any query with [`Processor.value`](/reference/swift/processor#api-processor-value) or directly in `variables:`. Extract structured results from a [`Value`](/reference/swift/value#api-value) by serializing with `method: "json"`, `"text"`, `"xml"`, or `"adaptive"`, then decoding JSON with `JSONDecoder`:

```swift
let json = try processor.evaluate(
    "array { /jobs/job[@status = 'queued']/@name ! string() }",
    context: jobs
).serialize(["method": "json"])
```

One [`Processor`](/reference/swift/processor#api-processor) exposes the full SXML engine:

| Need | Entry point |
| --- | --- |
| XPath 4.0 expressions | [`Processor.compile`](/reference/swift/processor#api-processor-compile) · [`Processor.evaluate`](/reference/swift/processor#api-processor-evaluate) |
| XQuery 4.0 queries and updates | [`Processor.compileQuery`](/reference/swift/processor#api-processor-compilequery) ([`XQuery.evaluate`](/reference/swift/xquery#api-xquery-evaluate), [`XQuery.run`](/reference/swift/xquery#api-xquery-run)) |
| XSLT 4.0 transformations | [`Processor.compileStylesheet`](/reference/swift/processor#api-processor-compilestylesheet) ([`Stylesheet.transform`](/reference/swift/stylesheet#api-stylesheet-transform)) |
| XSD 1.1 & ISO Schematron validation | [`Processor.compileSchema`](/reference/swift/processor#api-processor-compileschema) · [`Processor.compileSchematron`](/reference/swift/processor#api-processor-compileschematron) |
| EXI 1.0 binary XML | [`Processor.encodeExi`](/reference/swift/processor#api-processor-encodeexi) · [`Processor.parseExi`](/reference/swift/processor#api-processor-parseexi) |
| `.fast` bundles & `.sxmlc` bytecode | [`Sxml.openBundle`](/reference/swift/sxml#api-sxml-openbundle) · [`Processor.runBundle`](/reference/swift/processor#api-processor-runbundle) · [`Processor.mountBundle`](/reference/swift/processor#api-processor-mountbundle) · [`Processor.loadQuery`](/reference/swift/processor#api-processor-loadquery) |
| HTML, CSV, iXML, tree-sitter, graph, lex | Call [`fn:parse-html`](/reference/fn/parse-html), [`fn:csv-to-xml`](/reference/fn/csv-to-xml), [`fn:invisible-xml`](/reference/fn/invisible-xml), or [`tree-sitter:parse`](/reference/tree-sitter/parse) inside XPath or XQuery |

Browse the full [Swift API reference](/reference/swift/) and the [Concepts & Host API](/guide/concepts) cross-binding map.

## Concurrency and lifetime rules

A [`Processor`](/reference/swift/processor#api-processor) is single-threaded and intentionally not `Sendable`: Swift 6 strict concurrency rejects sharing one across isolation domains at compile time. Create one [`Processor`](/reference/swift/processor#api-processor) per actor or task when running queries concurrently. Every child object retains its [`Processor`](/reference/swift/processor#api-processor), so destroying the processor is deferred until all derived values and compiled programs are released.
