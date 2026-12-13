package dev.tinyactors.sxml

/** The initial mode of a transformation (XSLT 4.0, 2.4.3).
 *  [ResultDelivery] is generated in Generated.kt from bindings/host/api.xml. */
sealed class InitialMode {
    /** A mode by NCName or Q{uri}local. */
    class Named(val name: String) : InitialMode()

    /** The unnamed mode, also when the stylesheet declares another
     *  default mode. */
    data object Unnamed : InitialMode()
}

/** A secondary result: what one xsl:result-document made (XSLT 4.0, 26.2). */
class ResultDocument internal constructor(
    /** Its href resolved against the base output URI. */
    val uri: String,
    /** [ResultDelivery.SERIALIZED]: the text. */
    val output: String?,
    /** [ResultDelivery.RAW] and [ResultDelivery.TREE]: the value, yours to
     *  close. */
    val value: Value?,
)

/** What a transformation made. Closing it closes its values. */
class TransformResult internal constructor(
    /** The principal result serialized ([ResultDelivery.SERIALIZED]). */
    val output: String?,
    /** The principal result as a value ([ResultDelivery.RAW],
     *  [ResultDelivery.TREE]). */
    val value: Value?,
    /** In the order they completed. */
    val resultDocuments: List<ResultDocument>,
) : AutoCloseable {
    override fun close() {
        value?.close()
        for (document in resultDocuments) {
            document.value?.close()
        }
    }
}

/**
 * A compiled XSLT 4.0 stylesheet (include/sxml/xslt.h), run many times.
 * [Processor.compileStylesheet] makes it.
 *
 * Golden file: the Stylesheet class of bindings/javascript/src/index.ts.
 */
class Stylesheet internal constructor(val processor: Processor, stylesheet: CoreStylesheet) : AutoCloseable {
    private val native = NativeHandle(this, processor, stylesheet, "stylesheet")

    /**
     * Runs one transformation (XSLT 4.0, 2.3): applies templates to the
     * source, or calls [initialTemplate] or [initialFunction]. Inputs are
     * those [Processor.value] takes.
     *
     * @param source the global context item (2.4.2): its document is the
     *   default initial match selection.
     * @param initialMatchSelection the initial match selection, when it is
     *   not the source.
     * @param initialMode default: the stylesheet's default mode.
     * @param initialTemplate calls this named template instead of applying
     *   templates (2.4.4), by NCName or Q{uri}local. Without source and
     *   initialMatchSelection, xsl:initial-template is called.
     * @param initialFunction calls this stylesheet function with [args]
     *   instead (2.4.5).
     * @param parameters the stylesheet parameters.
     * @param templateParameters parameters of the initial template or of
     *   the template rules.
     * @param baseOutputUri against which relative hrefs of
     *   xsl:result-document resolve.
     * @param delivery the principal result's delivery.
     * @param resultDocumentDelivery the result documents' delivery.
     * @param serialization serialization parameters replacing the unnamed
     *   xsl:output's, as fn:serialize takes them (keys may be camelCase).
     * @param messages receives xsl:message and xsl:assert output, after
     *   the transformation (also when it throws).
     * @param output with delivery [ResultDelivery.SERIALIZED], receives the
     *   principal result a chunk at a time as it is serialized, instead of
     *   [TransformResult.output].
     * @param resultDocumentOutput with resultDocumentDelivery
     *   [ResultDelivery.SERIALIZED], chooses the sink of each result
     *   document by its URI as it begins; null gathers it as
     *   [ResultDocument.output]. A document whose transformation fails
     *   while it is open is aborted. Documents with a sink are not in
     *   [TransformResult.resultDocuments].
     * @param streamedSource the absolute URI of a principal source to
     *   stream (XSLT 4.0, 2.4.3): the resolver is asked for it
     *   ([ResourceKind.XML_DOCUMENT]) and may answer with
     *   [Resource.Chunks]. When the initial mode is streamable, its nodes
     *   are read as they are parsed and never held whole. Applies
     *   templates; not with source or initialMatchSelection.
     */
    fun transform(
        source: Any? = null,
        initialMatchSelection: Any? = null,
        initialMode: InitialMode? = null,
        initialTemplate: String? = null,
        initialFunction: String? = null,
        args: List<Any?> = emptyList(),
        parameters: Map<String, Any?> = emptyMap(),
        templateParameters: Map<String, Any?> = emptyMap(),
        tunnelParameters: Map<String, Any?> = emptyMap(),
        baseOutputUri: String? = null,
        delivery: ResultDelivery = ResultDelivery.SERIALIZED,
        resultDocumentDelivery: ResultDelivery = ResultDelivery.SERIALIZED,
        serialization: Map<String, Any?>? = null,
        messages: ((Message) -> Unit)? = null,
        output: OutputSink? = null,
        resultDocumentOutput: ((String) -> OutputSink?)? = null,
        streamedSource: String? = null,
    ): TransformResult {
        require(output == null || delivery == ResultDelivery.SERIALIZED) {
            "sxml: an output sink without delivery SERIALIZED"
        }
        require(streamedSource == null || (source == null && initialMatchSelection == null)) {
            "sxml: a streamed source beside a source or initial match selection"
        }
        val state = processor.state
        // With a sink, the serialized results are written in chunks (D294).
        val writesDocuments = resultDocumentOutput != null && resultDocumentDelivery == ResultDelivery.SERIALIZED
        val router = if (output != null || writesDocuments) OutputRouter(output, resultDocumentOutput) else null
        val sideResults = ArrayList<SideResult>()
        val outcome = synchronized(state) {
            state.enter()
            val stylesheet = native.get()
            val made = ArrayList<Value>()
            try {
                runCatching {
                    fun input(data: Any?): Core.Sequence? = if (data == null) null else processor.input(data, made).sequence()
                    val inputs = TransformInputs(
                        context = input(source),
                        selection = input(initialMatchSelection),
                        stylesheetParameters = processor.inputs(parameters, made),
                        templateParameters = processor.inputs(templateParameters, made),
                        tunnelParameters = processor.inputs(tunnelParameters, made),
                        arguments = args.map { processor.input(it, made).sequence() },
                        modeName = (initialMode as? InitialMode.Named)?.name,
                        templateName = initialTemplate,
                        functionName = initialFunction,
                        baseOutputUri = baseOutputUri ?: "",
                        serializationOptions = processor.serializationOptions(serialization)?.also { made.add(it) }?.sequence(),
                        invocationKind = when {
                            initialFunction != null -> CoreEnum.XsltInvocationKind.CALL_FUNCTION
                            initialTemplate != null ||
                                (source == null && initialMatchSelection == null && streamedSource == null) ->
                                CoreEnum.XsltInvocationKind.CALL_TEMPLATE
                            else -> CoreEnum.XsltInvocationKind.APPLY_TEMPLATES
                        },
                        delivery = delivery.number,
                        resultDocumentDelivery = resultDocumentDelivery.number,
                        selectsUnnamedMode = initialMode == InitialMode.Unnamed,
                        streamedSourceUri = streamedSource,
                        writesDocuments = writesDocuments,
                    )
                    processor.transformWith(stylesheet, inputs, processor.chunked(router), sideResults)
                }
            } finally {
                for (value in made) {
                    value.close()
                }
            }
        }
        // The sinks end with the call: aborted when it failed.
        val sinkError = router?.let { runCatching { it.finish(outcome.exceptionOrNull()) }.exceptionOrNull() }
        deliverMessages(sideResults, messages)
        val resultDocuments = (router?.gathered ?: emptyList()) +
            sideResults.filter { it.kind == SideResult.RESULT_DOCUMENT }.map { side ->
                ResultDocument(side.uri, if (side.first == null) side.text else null, side.first)
            }
        val failure = sinkError ?: outcome.exceptionOrNull()
        if (failure != null) {
            outcome.getOrNull()?.first?.close()
            for (document in resultDocuments) {
                document.value?.close()
            }
            throw failure
        }
        val (value, bytes) = outcome.getOrThrow()
        if (delivery == ResultDelivery.SERIALIZED) {
            value.close()
            val principal = when {
                output != null -> null
                router != null -> router.principalOutput
                else -> bytes.decodeToString()
            }
            return TransformResult(principal, null, resultDocuments)
        }
        return TransformResult(null, value, resultDocuments)
    }

    /** Releases the stylesheet. Idempotent. */
    override fun close() = native.close()

    internal fun stylesheet(): CoreStylesheet = native.get()
}

/** A compiled stylesheet. */
internal class CoreStylesheet(private val core: CoreProcessor, val stylesheet: Long) : CoreOwned {
    override fun release() {
        core.memory.call(Core.XsltStylesheetDestroyFrame) { stylesheet = this@CoreStylesheet.stylesheet }
    }
}

/** Compiles a stylesheet whose principal module is [text], with its
 *  static parameters (XSLT 4.0, 9.6). */
internal fun CoreProcessor.compileStylesheet(text: ByteArray, baseUri: String, parameters: Map<String, Core.Sequence>): CoreStylesheet =
    calling {
        val (bindings, bindingCount) = variableBindings(this, parameters)
        val slot = arena.allocate(8)
        check(arena.call(Core.XsltStylesheetCreateFrame) {
            allocator.copyFrom(this@compileStylesheet.allocator)
            configuration = arena.allocate(Core.XsltStylesheetConfiguration).apply {
                processor = this@compileStylesheet.processor
                arena.put(principalModuleText, text)
                staticParameters.variableBindings = bindings
                staticParameters.variableBindingCount = bindingCount
                arena.put(staticContext.staticBaseUri, baseUri)
                principalModuleSource = CoreEnum.XsltPrincipalModuleSource.TEXT
                errorRecord = record.coreAddress
            }.coreAddress
            stylesheet = slot.address
        }.returned)
        CoreStylesheet(this@compileStylesheet, slot.buffer.getLong(0))
    }

/** What one transformation reads, as values of its processor. */
internal class TransformInputs(
    val context: Core.Sequence?,
    val selection: Core.Sequence?,
    val stylesheetParameters: Map<String, Core.Sequence>,
    val templateParameters: Map<String, Core.Sequence>,
    val tunnelParameters: Map<String, Core.Sequence>,
    val arguments: List<Core.Sequence>,
    val modeName: String?,
    val templateName: String?,
    val functionName: String?,
    val baseOutputUri: String,
    /** Replace the unnamed output definition's serialization parameters,
     *  method included, as sxml transform's --method replaces its method. */
    val serializationOptions: Core.Sequence?,
    val invocationKind: Int,
    val delivery: Int,
    val resultDocumentDelivery: Int,
    val selectsUnnamedMode: Boolean,
    val streamedSourceUri: String?,
    /** Serialized result documents go to [output] between their opened
     *  and closed events (D294); otherwise the collector keeps them. */
    val writesDocuments: Boolean,
)

/**
 * Runs one transformation and returns the principal result and its bytes
 * (none when it goes to [output], or is not serialized). Adds to
 * [sideResults] each trace event and each result document the collector
 * kept, also when it fails: those completed before the failure.
 */
internal fun Processor.transformWith(
    stylesheet: CoreStylesheet,
    inputs: TransformInputs,
    output: ChunkedOutput?,
    sideResults: MutableList<SideResult>,
): Pair<Value, ByteArray> {
    val core = state.processor
    return core.calling {
        val (stylesheetParameters, stylesheetParameterCount) = core.variableBindings(this, inputs.stylesheetParameters)
        val (templateParameters, templateParameterCount) = core.variableBindings(this, inputs.templateParameters)
        val (tunnelParameters, tunnelParameterCount) = core.variableBindings(this, inputs.tunnelParameters)
        val (arguments, argumentElements) = arena.array(Core.Sequence, inputs.arguments.size)
        for ((element, argument) in argumentElements.zip(inputs.arguments)) element.copyFrom(argument)
        fun name(name: String?): Int = if (name == null) 0 else core.internName(this, name)
        val definition = arena.allocate(Core.XsltOutputDefinition)
        check(arena.call(Core.XsltStylesheetGetOutputDefinitionFrame) {
            this.stylesheet = stylesheet.stylesheet
            outputDefinition = definition.coreAddress
        }.returned)
        if (inputs.serializationOptions != null) {
            check(core.readSerializationParameters(this, inputs.serializationOptions, definition.serializationParameters))
            definition.hasSerializationMethod = true
        }
        val slot = arena.allocate(8)
        check(arena.call(Core.XsltResultDocumentCollectorCreateFrame) {
            allocator.copyFrom(core.allocator)
            configuration = arena.allocate(Core.XsltResultDocumentCollectorConfiguration).apply {
                allocator.copyFrom(core.allocator)
                resultDelivery = inputs.resultDocumentDelivery
            }.coreAddress
            collector = slot.address
        }.returned)
        val collector = slot.buffer.getLong(0)
        val result = arena.allocate(Core.Sequence)
        try {
            val bytes = core.writing(this, output) { stream ->
                val handler = if (inputs.writesDocuments && output != null) {
                    documentWriter(this, output, stream)
                } else {
                    arena.call(Core.XsltResultDocumentCollectorAsHandlerFrame) { this.collector = collector }.returned
                }
                val status = arena.call(Core.XsltStylesheetTransformFrame) {
                    this.stylesheet = stylesheet.stylesheet
                    request = arena.allocate(Core.XsltTransformationRequest).apply {
                        if (inputs.context != null) {
                            dynamicContext.hasContextValue = true
                            dynamicContext.contextValue.copyFrom(inputs.context)
                        }
                        dynamicContext.variableBindings.variableBindings = stylesheetParameters
                        dynamicContext.variableBindings.variableBindingCount = stylesheetParameterCount
                        dynamicContext.traceSink.copyFrom(core.traceSink(this@calling, sideResults))
                        if (inputs.selection != null) {
                            hasInitialMatchSelection = true
                            initialMatchSelection.copyFrom(inputs.selection)
                        }
                        this.templateParameters.variableBindings = templateParameters
                        this.templateParameters.variableBindingCount = templateParameterCount
                        this.tunnelParameters.variableBindings = tunnelParameters
                        this.tunnelParameters.variableBindingCount = tunnelParameterCount
                        functionArguments.sequences = arguments
                        functionArguments.sequenceCount = inputs.arguments.size.toLong()
                        inputs.streamedSourceUri?.let { arena.put(streamedSourceUri, it) }
                        arena.put(baseOutputUri, inputs.baseOutputUri)
                        outputDefinition = definition.coreAddress
                        outputStream.copyFrom(stream)
                        resultDocumentHandler.copyFrom(handler)
                        errorRecord = record.coreAddress
                        initialModeName.index = name(inputs.modeName)
                        initialTemplateName.index = name(inputs.templateName)
                        initialFunctionName.index = name(inputs.functionName)
                        invocationKind = inputs.invocationKind
                        resultDelivery = inputs.delivery
                        selectsUnnamedMode = inputs.selectsUnnamedMode
                    }.coreAddress
                    principalResult = result.coreAddress
                }.returned
                // Result documents closed before a failure stay with the
                // collector (xslt.h): the host sees them with the error.
                addResultDocuments(this, collector, inputs.resultDocumentDelivery, sideResults)
                status
            }
            Value(this@transformWith, core.value(result)) to bytes
        } finally {
            arena.call(Core.XsltResultDocumentCollectorDestroyFrame) { this.collector = collector }
        }
    }
}

/** A result document handler that serializes each result document into
 *  [stream] between its opened and closed events (D294). */
private fun Processor.documentWriter(call: CoreCall, output: ChunkedOutput, stream: Core.OutputStream): Core.XsltResultDocumentHandler {
    val core = state.processor
    val target = CoreTarget(call.arena, CoreCallbacks { callback, address ->
        when (callback) {
            CoreCallback.XSLT_RESULT_DOCUMENT_HANDLER_OPERATIONS_OPEN -> {
                val frame = Core.XsltResultDocumentHandlerOperationsOpenFrame.of(address)
                val request = Core.XsltResultDocumentRequest.of(frame.request)
                val target = Core.XsltResultDocumentTarget.of(frame.target)
                target.outputStream.copyFrom(stream)
                target.resultDelivery = CoreEnum.XsltResultDelivery.SERIALIZED
                frame.returned = core.callback {
                    output.mark(OutputRouter.EVENT_RESULT_DOCUMENT_OPENED, request.absoluteUri.toByteArray(), false)
                }
            }
            CoreCallback.XSLT_RESULT_DOCUMENT_HANDLER_OPERATIONS_CLOSE -> {
                val frame = Core.XsltResultDocumentHandlerOperationsCloseFrame.of(address)
                val document = Core.XsltResultDocument.of(frame.resultDocument)
                frame.returned = core.callback {
                    output.mark(OutputRouter.EVENT_RESULT_DOCUMENT_CLOSED, document.absoluteUri.toByteArray(), document.isAbandoned)
                }
            }
        }
    })
    call.closing(target)
    return call.arena.allocate(Core.XsltResultDocumentHandler).apply {
        state = target.address
        operations = Native.coreOperations(CoreOperations.XSLT_RESULT_DOCUMENT_HANDLER)
    }
}

/** Adds each result document [collector] holds as a RESULT_DOCUMENT side
 *  result: its URI, and its bytes or its value (XSLT 4.0, 26.2). */
private fun Processor.addResultDocuments(call: CoreCall, collector: Long, delivery: Int, sideResults: MutableList<SideResult>) {
    val core = state.processor
    val count = call.arena.call(Core.XsltResultDocumentCollectorGetResultDocumentCountFrame) {
        this.collector = collector
    }.returned
    for (index in 0 until count) {
        val document = call.arena.allocate(Core.XsltCollectedResultDocument)
        call.check(call.arena.call(Core.XsltResultDocumentCollectorGetResultDocumentFrame) {
            this.collector = collector
            resultDocumentIndex = index
            resultDocument = document.coreAddress
        }.returned)
        val value = if (delivery == CoreEnum.XsltResultDelivery.SERIALIZED) null
        else Value(this, core.retained(call, document.value))
        sideResults.add(
            SideResult(
                SideResult.RESULT_DOCUMENT,
                document.absoluteUri.toByteArray().decodeToString(),
                document.serializedBytes.toByteArray().decodeToString(),
                "",
                value,
                null,
                0,
                0,
                false,
            ),
        )
    }
}
