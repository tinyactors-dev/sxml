# Embed SXML in Kotlin

Drop one self-loading JAR into a JVM project or one AAR into an Android app directly from GitHub Releases, with no CMake, JNI path flags, or external repository setup.

## Install from GitHub Releases

Kotlin releases are published directly on [GitHub Releases](https://github.com/tinyactors-dev/sxml/releases/tag/v0.7.1).

**JVM (Linux, macOS, Windows):** Download `sxml-0.7.1-jvm.jar`. It bundles the compiled `dev.tinyactors.sxml` classes, the UCA collation table, and prebuilt JNI shared libraries for Linux, macOS, and Windows (`x86_64` and `aarch64`). On first use, the library extracts and loads the matching native binary automatically with no `-Djava.library.path` needed.

```sh
mkdir -p libs
curl -fsSLo libs/sxml-0.7.1-jvm.jar \
  https://github.com/tinyactors-dev/sxml/releases/download/v0.7.1/sxml-0.7.1-jvm.jar
```

Add it in Gradle (`build.gradle.kts`):

```kotlin
dependencies {
    implementation(files("libs/sxml-0.7.1-jvm.jar"))
}
```

Or compile and run directly from the command line:

```sh
kotlinc -cp libs/sxml-0.7.1-jvm.jar Main.kt -include-runtime -d app.jar
java -cp app.jar:libs/sxml-0.7.1-jvm.jar MainKt
```

**Android (API 24+, 16 KB page-aligned):** Download `sxml-0.7.1.aar` (`arm64-v8a`, `armeabi-v7a`, `x86_64`, and `x86`), place it in `app/libs/`, and add it to `app/build.gradle.kts`:

```kotlin
dependencies {
    implementation(files("libs/sxml-0.7.1.aar"))
}
```

## Parse a document and evaluate XPath

Open a [`Processor`](/reference/kotlin/processor#api-processor) inside a `use` block (`AutoCloseable`), parse XML from a `String` or `ByteArray`, compile an XPath expression once, and evaluate it with bound variables:

```kotlin
import dev.tinyactors.sxml.Processor

fun main() {
    Processor().use { processor ->
        val jobs = processor.parse("<jobs><job status='queued'/><job status='done'/></jobs>")
        val expression = processor.compile("count(/jobs/job[@status = \$state])", variables = listOf("state"))
        expression.evaluate(context = jobs, variables = mapOf("state" to "queued")).use { count ->
            println("Queued jobs: ${count.serialize(mapOf("method" to "text"))}")
        }
    }
}
```

The example prints `Queued jobs: 1`.

## Languages, values, and bundles

Pass Kotlin strings, numbers, lists, and maps into any query with [`Processor.value`](/reference/kotlin/processor#api-processor-value) or directly in `variables`. Extract structured results from a [`Value`](/reference/kotlin/value#api-value) by serializing with `mapOf("method" to "json")` (or `"text"`, `"xml"`, `"adaptive"`) and parsing with your JSON library:

```kotlin
val json = processor.evaluate(
    "array { /jobs/job[@status = 'queued']/@name ! string() }",
    context = jobs,
).use { it.serialize(mapOf("method" to "json")) }
```

One [`Processor`](/reference/kotlin/processor#api-processor) exposes the full SXML engine:

| Need | Entry point |
| --- | --- |
| XPath 4.0 expressions | [`Processor.compile`](/reference/kotlin/processor#api-processor-compile) · [`Processor.evaluate`](/reference/kotlin/processor#api-processor-evaluate) |
| XQuery 4.0 queries and updates | [`Processor.compileQuery`](/reference/kotlin/processor#api-processor-compilequery) ([`XQuery.evaluate`](/reference/kotlin/xquery#api-xquery-evaluate), [`XQuery.run`](/reference/kotlin/xquery#api-xquery-run)) |
| XSLT 4.0 transformations | [`Processor.compileStylesheet`](/reference/kotlin/processor#api-processor-compilestylesheet) ([`Stylesheet.transform`](/reference/kotlin/stylesheet#api-stylesheet-transform)) |
| XSD 1.1 & ISO Schematron validation | [`Processor.compileSchema`](/reference/kotlin/processor#api-processor-compileschema) · [`Processor.compileSchematron`](/reference/kotlin/processor#api-processor-compileschematron) |
| EXI 1.0 binary XML | [`Processor.encodeExi`](/reference/kotlin/processor#api-processor-encodeexi) · [`Processor.parseExi`](/reference/kotlin/processor#api-processor-parseexi) |
| `.fast` bundles & `.sxmlc` bytecode | [`Sxml.openBundle`](/reference/kotlin/sxml#api-sxml-openbundle) · [`Processor.runBundle`](/reference/kotlin/processor#api-processor-runbundle) · [`Processor.mountBundle`](/reference/kotlin/processor#api-processor-mountbundle) · [`Processor.loadQuery`](/reference/kotlin/processor#api-processor-loadquery) |
| HTML, CSV, iXML, tree-sitter, graph, lex | Call [`fn:parse-html`](/reference/fn/parse-html), [`fn:csv-to-xml`](/reference/fn/csv-to-xml), [`fn:invisible-xml`](/reference/fn/invisible-xml), or [`tree-sitter:parse`](/reference/tree-sitter/parse) inside XPath or XQuery |

On the JVM, the embedded JNI library is extracted once into a content-hashed directory under `java.io.tmpdir` (override with `-Dsxml.cache.dir=/path`) and reused across launches. Browse the full [Kotlin API reference](/reference/kotlin/) and the [Concepts & Host API](/guide/concepts) cross-binding map.

## Resource cleanup and threading

[`Processor`](/reference/kotlin/processor#api-processor), [`Value`](/reference/kotlin/value#api-value), [`XPathExpression`](/reference/kotlin/xpathexpression#api-xpathexpression), [`XQuery`](/reference/kotlin/xquery#api-xquery), [`Stylesheet`](/reference/kotlin/stylesheet#api-stylesheet), [`Schema`](/reference/kotlin/schema#api-schema), [`Schematron`](/reference/kotlin/schematron#api-schematron), and [`Bundle`](/reference/kotlin/bundle#api-bundle) implement `AutoCloseable`. Close short-lived results with `use { ... }` to release native memory promptly; unclosed handles are also freed by a `Cleaner` when unreachable. Calls on a single [`Processor`](/reference/kotlin/processor#api-processor) synchronize internally, while separate [`Processor`](/reference/kotlin/processor#api-processor) instances run concurrently without sharing state.
