package dev.tinyactors.sxml

/**
 * A processor (include/sxml/processor.h): its name pool, types and items.
 * Values, expressions, queries, stylesheets and schemas belong to the
 * processor that made them and hold it strongly. Closing it closes
 * everything it made; a processor that is never closed is released after
 * it is unreachable (D238).
 *
 * One thread at a time uses a processor (D35): every call holds its lock,
 * so threads that share one take turns; separate processors run in
 * parallel.
 *
 * @param resolver answers fn:doc, fn:unparsed-text and the other resource
 *   requests; without one, no resource is available.
 * @param features the library's optional features the processor may use
 *   ([Sxml.features]); null for all of them. An unknown name is
 *   [IllegalArgumentException].
 * @param collationData the DUCET of the uca-collation feature (D213).
 * @param failingAllocationNumber for tests: the allocation to fail with
 *   [Status.OUT_OF_MEMORY], counted from the processor's first (D23); 0
 *   fails none.
 * @param outputChunkByteCount the size of the chunks an [OutputSink]
 *   receives, at least 1.
 */
class Processor(
    resolver: Resolver? = null,
    features: Set<String>? = null,
    collationData: CollationData = CollationData.Bundled,
    failingAllocationNumber: Int = 0,
    locations: SourceLocationPolicy = SourceLocationPolicy.AUTOMATIC,
    stepLimit: Long = 0,
    outputChunkByteCount: Int = 65536,
) : AutoCloseable {
    internal val state: ProcessorState
    private val registration: NativeCleaner.Registration

    init {
        require(outputChunkByteCount >= 1) { "sxml: an outputChunkByteCount of $outputChunkByteCount" }
        val selected = features ?: Sxml.features
        val collationBytes: () -> ByteArray? = when (collationData) {
            CollationData.Bundled -> { -> Sxml.bundledCollationData }
            CollationData.None -> { -> null }
            is CollationData.Bytes -> {
                val bytes = collationData.bytes
                { -> bytes }
            }
        }
        state = ProcessorState(outputChunkByteCount)
        state.open(
            CoreProcessor(
                CoreProcessorConfiguration(
                    resolver = resolver,
                    features = selected,
                    collationData = collationBytes,
                    failingAllocationNumber = failingAllocationNumber.toLong(),
                    locations = locations.ordinal,
                    stepLimit = stepLimit,
                ),
            ),
        )
        val processorState = state
        registration = NativeCleaner.register(this) { synchronized(processorState) { processorState.destroy() } }
    }

    /** Parses an XML document (UTF-8 text) and returns its document node. */
    fun parse(xml: String, uri: String? = null): Value = parse(xml.encodeToByteArray(), uri)

    /** Parses an XML document in the encoding it declares (XML 1.0, 4.3.3). */
    fun parse(xml: ByteArray, uri: String? = null): Value = synchronized(state) {
        state.enter()
        Value(this, state.processor.parse(xml, uri ?: ""))
    }

    /**
     * Compiles an XPath 4.0 expression, for evaluating it many times.
     *
     * @param variables the external variables, as NCNames or Q{uri}local;
     *   each has type item()*.
     * @param namespaces prefix to URI, added to the default bindings (and
     *   to the prefixes of the processor's features, which they may rebind).
     */
    fun compile(
        expression: String,
        variables: List<String> = emptyList(),
        namespaces: Map<String, String> = emptyMap(),
        baseUri: String? = null,
    ): XPathExpression = synchronized(state) {
        state.enter()
        XPathExpression(this, state.processor.compile(expression, variables, namespaces, baseUri ?: ""), variables)
    }

    /** Compiles and evaluates an expression once; the variables are the
     *  keys of [variables]. */
    fun evaluate(
        expression: String,
        context: Any? = null,
        variables: Map<String, Any?> = emptyMap(),
        namespaces: Map<String, String> = emptyMap(),
        baseUri: String? = null,
    ): Value = synchronized(state) {
        compile(expression, variables.keys.toList(), namespaces, baseUri).use { compiled ->
            compiled.evaluate(context, variables)
        }
    }

    /**
     * Compiles an XQuery 4.0 main module, with the library modules it
     * imports ([ResourceKind.XQUERY_MODULE]), for evaluating it many times.
     *
     * @param namespaces prefix to URI, added to XQuery's predeclared
     *   prefixes (and to those of the processor's features); the prolog may
     *   rebind them.
     * @param baseUri the static base URI, against which module locations
     *   and fn:doc resolve.
     */
    fun compileQuery(
        query: String,
        namespaces: Map<String, String> = emptyMap(),
        baseUri: String? = null,
    ): XQuery = synchronized(state) {
        state.enter()
        XQuery(this, state.processor.compileQuery(query, namespaces, baseUri ?: ""))
    }

    /**
     * Compiles an XSLT 4.0 stylesheet (UTF-8 text), with the modules it
     * includes and imports ([ResourceKind.XSLT_MODULE]) and the packages it
     * uses ([ResourceKind.XSLT_PACKAGE]), for running it many times.
     *
     * @param baseUri the principal module's URI, against which xsl:include,
     *   xsl:import and fn:doc resolve.
     * @param staticParameters the static parameters (XSLT 4.0, 9.6), by
     *   NCName or Q{uri}local; inputs as [value] takes them.
     */
    fun compileStylesheet(
        stylesheet: String,
        baseUri: String? = null,
        staticParameters: Map<String, Any?> = emptyMap(),
    ): Stylesheet = compileStylesheet(stylesheet.encodeToByteArray(), baseUri, staticParameters)

    /** Compiles a stylesheet in the encoding it declares, as the text
     *  overload does. */
    fun compileStylesheet(
        stylesheet: ByteArray,
        baseUri: String? = null,
        staticParameters: Map<String, Any?> = emptyMap(),
    ): Stylesheet = synchronized(state) {
        state.enter()
        val made = ArrayList<Value>()
        try {
            Stylesheet(this, state.processor.compileStylesheet(stylesheet, baseUri ?: "", inputs(staticParameters, made)))
        } finally {
            for (value in made) {
                value.close()
            }
        }
    }

    /**
     * Compiles an XSD 1.1 schema from its documents, with every document
     * they include, import, redefine or override
     * ([ResourceKind.SCHEMA_DOCUMENT]). Throws a [SchemaException] with
     * every report when the schema has errors.
     *
     * @param baseUri against which the URIs of [SchemaDocument.Resolved]
     *   resolve.
     */
    fun compileSchema(documents: List<SchemaDocument>, baseUri: String? = null): Schema = synchronized(state) {
        state.enter()
        val reports = ArrayList<SchemaReport>()
        val schema = try {
            state.processor.compileSchema(documents, baseUri ?: "", reports)
        } catch (failure: SxmlException) {
            throw SchemaException(failure, reports)
        }
        Schema(this, schema)
    }

    /** Compiles a schema of one document. */
    fun compileSchema(document: SchemaDocument, baseUri: String? = null): Schema =
        compileSchema(listOf(document), baseUri)

    /** Compiles a schema of one document's text, without a URI. */
    fun compileSchema(text: String, baseUri: String? = null): Schema =
        compileSchema(listOf(SchemaDocument.Text(text)), baseUri)

    /** Encodes a document or element node as an EXI 1.0 byte stream. */
    fun encodeExi(node: Value, options: ExiEncodeOptions = ExiEncodeOptions()): ByteArray =
        encodeExiWith(this, node, options)

    /** Encodes a document or element node as an EXI 1.0 byte stream using [options]. */
    fun encodeExi(node: Value, options: ExiOptions): ByteArray =
        encodeExiWith(this, node, ExiEncodeOptions(options = options))

    /** Decodes an EXI 1.0 byte stream into a document node. */
    fun parseExi(data: ByteArray, uri: String? = null, options: ExiOptions = ExiOptions()): Value =
        parseExiWith(this, data, uri, options)

    /** Compiles an ISO Schematron schema from XML text. */
    fun compileSchematron(
        text: String,
        uri: String? = null,
        baseUri: String? = null,
        phase: String? = null,
        parameters: Map<String, String> = emptyMap(),
    ): Schematron = compileSchematronWith(this, text.encodeToByteArray(), uri, baseUri, phase, parameters)

    /** Compiles an ISO Schematron schema from XML bytes in their declared encoding. */
    fun compileSchematron(
        bytes: ByteArray,
        uri: String? = null,
        baseUri: String? = null,
        phase: String? = null,
        parameters: Map<String, String> = emptyMap(),
    ): Schematron = compileSchematronWith(this, bytes, uri, baseUri, phase, parameters)

    /** Resolves and compiles an ISO Schematron schema by URI through the processor's resolver. */
    fun compileSchematronFromUri(
        uri: String,
        baseUri: String? = null,
        phase: String? = null,
        parameters: Map<String, String> = emptyMap(),
    ): Schematron = compileSchematronWith(this, null, uri, baseUri, phase, parameters)

    /**
     * Converts host data to a value: a [Value] of this processor as it is,
     * a String as an xs:string, and JSON-shaped data (Number, Boolean,
     * null, List, Array, Map with String keys) as fn:parse-json reads it
     * (D138). Anything else is [IllegalArgumentException].
     */
    fun value(data: Any?): Value = synchronized(state) {
        state.enter()
        if (data is Value) {
            checkOwn(data)
            return data
        }
        if (data is String) {
            return Value(this, state.processor.string(data))
        }
        val json = state.processor.string(jsonText(data))
        try {
            val expression = state.jsonExpression
                ?: state.processor.compile("parse-json(\$json)", listOf("json"), emptyMap(), "").also { state.jsonExpression = it }
            return evaluateValue(expression, null, listOf(json.sequence))
        } finally {
            json.release()
        }
    }

    /**
     * Serializes a value: by the adaptive method when [options] is null,
     * else as fn:serialize with them (method xml unless they name another;
     * keys may be camelCase, as `omitXmlDeclaration`).
     */
    fun serialize(value: Value, options: Map<String, Any?>? = null): String = synchronized(state) {
        state.enter()
        checkOwn(value)
        val optionsValue = serializationOptions(options) ?: return serializeWith(value, null)
        optionsValue.use { serializeWith(value, it) }
    }

    /** Serializes a value as [serialize] does, into [sink] a chunk at a
     *  time. */
    fun serializeTo(value: Value, options: Map<String, Any?>? = null, sink: OutputSink): Unit = synchronized(state) {
        state.enter()
        checkOwn(value)
        val optionsValue = serializationOptions(options)
        try {
            serializeWith(value, optionsValue, sink)
        } finally {
            optionsValue?.close()
        }
    }

    /** The allocations the processor holds, for leak checks in tests; after
     *  close(), those left when it was destroyed (0 unless something
     *  leaked). */
    fun liveAllocationCount(): Int = synchronized(state) {
        if (state.isClosed) {
            return state.leakedAllocationCount
        }
        state.processor.liveAllocationCount.toInt()
    }

    /** Releases the processor and everything made with it: values,
     *  expressions, queries, stylesheets and schemas. Idempotent. */
    override fun close() {
        registration.clean()
    }

    // ------------------------------------------------- For the binding

    /** Throws unless value belongs to this processor. */
    internal fun checkOwn(value: Value) {
        require(value.processor === this) { "sxml: the value belongs to another processor" }
    }

    /** An input as a value of this processor; values it made are added to
     *  made, for the caller to close. */
    internal fun input(data: Any?, made: MutableList<Value>): Value {
        if (data is Value) {
            checkOwn(data)
            return data
        }
        val value = value(data)
        made.add(value)
        return value
    }

    /** options as the map fn:serialize takes, keys in kebab case; null for
     *  none. The caller holds the lock and closes the value. */
    internal fun serializationOptions(options: Map<String, Any?>?): Value? {
        if (options == null) {
            return null
        }
        val parameters = options.mapKeys { (key, _) -> key.replace(Regex("[A-Z]")) { "-" + it.value.lowercase() } }
        return value(parameters)
    }

    /** Serializes value with a map of parameters this processor made. */
    internal fun serializeWithValue(value: Value, options: Value): String = synchronized(state) {
        state.enter()
        checkOwn(value)
        checkOwn(options)
        serializeWith(value, options)
    }

    /** Names bound to inputs, as values of this processor; values it made
     *  are added to made. */
    internal fun inputs(bindings: Map<String, Any?>, made: MutableList<Value>): Map<String, Core.Sequence> =
        bindings.mapValues { (_, data) -> input(data, made).sequence() }

    /** Evaluates an expression; the result is a new value. */
    internal fun evaluateValue(expression: CoreExpression, context: Core.Sequence?, values: List<Core.Sequence?>): Value {
        state.enter()
        return Value(this, state.processor.evaluate(expression, context, values))
    }

    /** The chunked output of a call that writes to [router]'s sinks; null
     *  without a router. */
    internal fun chunked(router: OutputRouter?): ChunkedOutput? =
        router?.let { ChunkedOutput(it, state.outputChunkByteCount) }

    /** Serializes value with a map of parameters, or by the adaptive
     *  method without; into sink when there is one (the text is then ""). */
    private fun serializeWith(value: Value, options: Value?, sink: OutputSink? = null): String {
        state.enter()
        val router = sink?.let { OutputRouter(it) }
        val output = router.finishing {
            state.processor.serialize(value.sequence(), options?.sequence(), chunked(router))
        }
        return if (sink == null) output.decodeToString() else ""
    }
}
