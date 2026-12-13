package dev.tinyactors.sxml

/**
 * A compiled XQuery 4.0 main module (include/sxml/xquery.h), evaluated
 * many times. [Processor.compileQuery] makes it.
 *
 * Golden file: the XQuery class of bindings/javascript/src/index.ts.
 */
class XQuery internal constructor(
    val processor: Processor,
    query: CoreQuery,
) : AutoCloseable {
    /** Whether its body is an updating expression (XQUF 3.0, 2.2): its
     *  result is then empty and its changes go to the update sink. */
    val isUpdating: Boolean = query.isUpdating
    private val native = NativeHandle(this, processor, query, "query")

    /**
     * Evaluates the query; the result is a new value.
     *
     * @param context the initial context value, an input as
     *   [Processor.value] takes it; null for none (XPDY0002 when the query
     *   needs it).
     * @param variables the external variables the prolog declares (XQuery
     *   4.0, 5.16), by NCName or Q{uri}local; names it does not declare
     *   are ignored, and a declared one without a value takes its default.
     * @param updates receives the trees an updating query changed and the
     *   documents fn:put stores, after the evaluation. Without it the trees
     *   are closed at once; without its putDocument, fn:put raises
     *   FOUP0002.
     * @param messages receives fn:trace and fn:message output, after the
     *   evaluation (also when it throws).
     */
    fun evaluate(
        context: Any? = null,
        variables: Map<String, Any?> = emptyMap(),
        updates: UpdateSink? = null,
        messages: ((Message) -> Unit)? = null,
    ): Value {
        val state = processor.state
        val sideResults = ArrayList<SideResult>()
        val outcome = synchronized(state) {
            state.enter()
            val query = native.get()
            val made = ArrayList<Value>()
            try {
                runCatching {
                    val contextValue = if (context == null) null else processor.input(context, made).sequence()
                    Value(processor, processor.evaluateQuery(query, contextValue, processor.inputs(variables, made), updates?.putDocument != null, sideResults))
                }
            } finally {
                for (value in made) {
                    value.close()
                }
            }
        }
        deliverMessages(sideResults, messages)
        deliverUpdates(sideResults, updates)
        return outcome.getOrThrow()
    }

    /** Serializes a value with the serialization parameters the query's
     *  output declarations give (XQuery 4.0, 5.22: method xml unless they
     *  name another). [Value.serialize] uses options instead. */
    fun serialize(value: Value): String = serializeOutput(value, null)

    /** Serializes a value as [serialize] does, into [sink] a chunk at a
     *  time. */
    fun serializeTo(value: Value, sink: OutputSink) {
        serializeOutput(value, sink)
    }

    private fun serializeOutput(value: Value, sink: OutputSink?): String = synchronized(processor.state) {
        val state = processor.state
        state.enter()
        processor.checkOwn(value)
        val query = native.get()
        val router = sink?.let { OutputRouter(it) }
        val output = router.finishing {
            state.processor.serializeQueryOutput(query, value.sequence(), processor.chunked(router))
        }
        if (sink == null) output.decodeToString() else ""
    }

    /** Evaluates the query and serializes its result as [serialize] does. */
    fun run(
        context: Any? = null,
        variables: Map<String, Any?> = emptyMap(),
        updates: UpdateSink? = null,
        messages: ((Message) -> Unit)? = null,
    ): String = evaluate(context, variables, updates, messages).use { result -> serialize(result) }

    /** Evaluates the query and serializes its result into [sink] a chunk
     *  at a time. */
    fun runTo(
        context: Any? = null,
        variables: Map<String, Any?> = emptyMap(),
        updates: UpdateSink? = null,
        messages: ((Message) -> Unit)? = null,
        sink: OutputSink,
    ) = evaluate(context, variables, updates, messages).use { result -> serializeTo(result, sink) }

    /** Releases the query. Idempotent. */
    override fun close() = native.close()

    internal fun query(): CoreQuery = native.get()
}

/** A compiled query and whether its body is an updating expression. */
internal class CoreQuery(private val core: CoreProcessor, val query: Long) : CoreOwned {
    val isUpdating: Boolean = core.memory.call(Core.XqueryQueryIsUpdatingFrame) { query = this@CoreQuery.query }.returned

    override fun release() {
        core.memory.call(Core.XqueryQueryDestroyFrame) { query = this@CoreQuery.query }
    }
}

/** Compiles an XQuery 4.0 main module with [namespaces] added to the
 *  predeclared prefixes and those of the processor's features. */
internal fun CoreProcessor.compileQuery(query: String, namespaces: Map<String, String>, baseUri: String): CoreQuery = calling {
    val (bindings, bindingCount) = namespaceBindings(this, namespaces)
    val slot = arena.allocate(8)
    check(arena.call(Core.XqueryQueryCreateFrame) {
        allocator.copyFrom(this@compileQuery.allocator)
        configuration = arena.allocate(Core.XqueryQueryConfiguration).apply {
            processor = this@compileQuery.processor
            arena.put(expressionText, query)
            arena.put(sourceName, "query")
            staticContext.namespaceBindings.namespaceBindings = bindings
            staticContext.namespaceBindings.namespaceBindingCount = bindingCount
            arena.put(staticContext.staticBaseUri, baseUri)
            errorRecord = record.coreAddress
        }.coreAddress
        this.query = slot.address
    }.returned)
    CoreQuery(this@compileQuery, slot.buffer.getLong(0))
}

/**
 * Evaluates [query]; adds to [sideResults] each trace event, each tree an
 * updating query changed and, when [acceptsPutDocuments], each document
 * fn:put stores (without, fn:put raises FOUP0002), also when it fails.
 */
internal fun Processor.evaluateQuery(
    query: CoreQuery,
    context: Core.Sequence?,
    variables: Map<String, Core.Sequence>,
    acceptsPutDocuments: Boolean,
    sideResults: MutableList<SideResult>,
): CoreValue {
    val core = state.processor
    return core.calling {
        val (bindings, bindingCount) = core.variableBindings(this, variables)
        val sink = CoreTarget(arena, CoreCallbacks { callback, address ->
            when (callback) {
                CoreCallback.XQUERY_UPDATE_SINK_OPERATIONS_RECEIVE_UPDATED_TREE -> {
                    val frame = Core.XqueryUpdateSinkOperationsReceiveUpdatedTreeFrame.of(address)
                    val tree = Core.XqueryUpdatedTree.of(frame.updatedTree)
                    frame.returned = core.callback {
                        val original = Value(this@evaluateQuery, core.retained(this, tree.originalRoot))
                        val updated = Value(this@evaluateQuery, core.retained(this, tree.updatedRoot))
                        sideResults.add(SideResult(SideResult.UPDATED_TREE, "", "", "", original, updated, 0, 0, false))
                    }
                }
                CoreCallback.XQUERY_UPDATE_SINK_OPERATIONS_RECEIVE_PUT_DOCUMENT -> {
                    val frame = Core.XqueryUpdateSinkOperationsReceivePutDocumentFrame.of(address)
                    val document = Core.XqueryPutDocument.of(frame.putDocument)
                    frame.returned = core.callback {
                        val node = Value(this@evaluateQuery, core.retained(this, document.node))
                        val parameters = if (core.isEmpty(this, document.serializationParameters)) null
                        else Value(this@evaluateQuery, core.retained(this, document.serializationParameters))
                        sideResults.add(
                            SideResult(SideResult.PUT_DOCUMENT, document.uri.toByteArray().decodeToString(), "", "", node, parameters, 0, 0, false),
                        )
                    }
                }
            }
        })
        closing(sink)
        // Without receive_put_document, fn:put fails with FOUP0002 (xquery.h).
        val operations = arena.allocate(Core.XqueryUpdateSinkOperations).apply {
            copyFrom(Core.XqueryUpdateSinkOperations.of(Native.coreOperations(CoreOperations.XQUERY_UPDATE_SINK)))
            if (!acceptsPutDocuments) receivePutDocument = 0
        }
        val result = arena.allocate(Core.Sequence)
        check(arena.call(Core.XqueryQueryEvaluateFrame) {
            this.query = query.query
            request = arena.allocate(Core.XqueryEvaluationRequest).apply {
                if (context != null) {
                    dynamicContext.hasContextValue = true
                    dynamicContext.contextValue.copyFrom(context)
                }
                dynamicContext.variableBindings.variableBindings = bindings
                dynamicContext.variableBindings.variableBindingCount = bindingCount
                dynamicContext.traceSink.copyFrom(core.traceSink(this@calling, sideResults))
                errorRecord = record.coreAddress
                updateSink.state = sink.address
                updateSink.operations = operations.coreAddress
            }.coreAddress
            this.result = result.coreAddress
        }.returned)
        core.value(result)
    }
}

/** Serializes [value] with the parameters of [query]'s output
 *  declarations, as [CoreProcessor.serialize] does. */
internal fun CoreProcessor.serializeQueryOutput(query: CoreQuery, value: Core.Sequence, output: ChunkedOutput?): ByteArray = calling {
    val request = arena.allocate(Core.SerializationRequest)
    request.value.copyFrom(value)
    request.serializationParameters.copyFrom(
        arena.call(Core.XqueryQueryGetSerializationParametersFrame) { this.query = query.query }.returned,
    )
    request.errorRecord = record.coreAddress
    writing(this, output) { stream ->
        arena.call(Core.SerializeSequenceFrame) {
            itemHeap = this@serializeQueryOutput.itemHeap
            this.request = request.coreAddress
            outputStream.copyFrom(stream)
        }.returned
    }
}

/**
 * Receives what an updating query changed, after the evaluation and in the
 * order of each tree's first update; documents fn:put stores come last.
 * Without [putDocument], fn:put raises FOUP0002 (D216). What it receives
 * is its to close.
 */
class UpdateSink(
    val updatedTree: ((UpdatedTree) -> Unit)? = null,
    val putDocument: ((PutDocument) -> Unit)? = null,
)

/** A tree an updating query changed (XQuery Update Facility 3.0,
 *  upd:applyUpdates): trees never change in sxml, so the update makes a
 *  new tree; putting it where the original was is the host's. */
class UpdatedTree internal constructor(
    /** The root as the query read it: a document node you bound, or a
     *  parentless node. */
    val original: Value,
    /** The root of the new tree with every change made. */
    val updated: Value,
) : AutoCloseable {
    override fun close() {
        original.close()
        updated.close()
    }
}

/** A document fn:put stores (XQUF 3.0, 6.1): writing it at [uri] is the
 *  host's. */
class PutDocument internal constructor(
    /** fn:put's $uri resolved against the static base URI. */
    val uri: String,
    val node: Value,
    /** fn:put's $params, or null. */
    val parameters: Value?,
) : AutoCloseable {
    /** The node serialized with [parameters] (method xml without). */
    fun serialize(): String =
        if (parameters != null) node.processor.serializeWithValue(node, parameters) else node.serialize()

    override fun close() {
        node.close()
        parameters?.close()
    }
}

/** Hands UPDATED_TREE and PUT_DOCUMENT side results to the sink; closes
 *  what it does not take. */
private fun deliverUpdates(results: List<SideResult>, sink: UpdateSink?) {
    for (result in results) {
        val original = result.first
        val second = result.second
        val receiveTree = sink?.updatedTree
        val receiveDocument = sink?.putDocument
        when {
            result.kind == SideResult.UPDATED_TREE && original != null && second != null && receiveTree != null ->
                receiveTree(UpdatedTree(original, second))
            result.kind == SideResult.PUT_DOCUMENT && original != null && receiveDocument != null ->
                receiveDocument(PutDocument(result.uri, original, second))
            result.kind == SideResult.UPDATED_TREE || result.kind == SideResult.PUT_DOCUMENT -> result.closeValues()
        }
    }
}
