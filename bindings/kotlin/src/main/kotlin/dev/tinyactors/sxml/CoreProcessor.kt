package dev.tinyactors.sxml

/*
 * A processor over core alone (D342, D343): everything the host shim did
 * for a processor, written in Kotlin over sxml_call. It owns a counting
 * allocator, the core processor, the resolver core calls back, and the
 * native memory those keep; values are owned sequences; a failure is the
 * error record core filled, read into an SxmlException.
 *
 * Every call holds the caller's lock (D35); the resolver, a byte reader
 * and an output stream run inside a call on the calling thread.
 */

private const val OK = CoreEnum.Status.OK

/** As sxml xpath: entity expansion is bounded, nesting is not. */
private const val MAXIMUM_EXPANSION_BYTE_COUNT = 4L * 1024 * 1024

/** The URI the uca-collation feature asks for its DUCET by. */
private const val DUCET_URI = "http://www.unicode.org/Public/UCA/16.0.0/allkeys.txt"

/** What the processor is made with: [Processor]'s parameters. */
internal class CoreProcessorConfiguration(
    val resolver: Resolver?,
    val features: Collection<String>,
    val collationData: () -> ByteArray?,
    val failingAllocationNumber: Long,
    val locations: Int,
    val stepLimit: Long,
)

/** Something a processor made that is released once: a value, a compiled
 *  expression, query, stylesheet or schema. */
internal interface CoreOwned {
    fun release()
}

/** A value: a sequence the binding owns, released with sxml_sequence_release. */
internal class CoreValue(private val core: CoreProcessor, val sequence: Core.Sequence) : CoreOwned {
    override fun release() = core.releaseSequence(sequence)
}

/** A compiled XPath expression and the names of its external variables,
 *  interned, in the order compile was given them. */
internal class CoreExpression(
    private val core: CoreProcessor,
    val expression: Long,
    val variableNames: IntArray,
) : CoreOwned {
    override fun release() {
        core.memory.call(Core.XpathExpressionDestroyFrame) { this.expression = this@CoreExpression.expression }
    }
}

/**
 * One call into core: the native memory of its frames and requests, freed
 * when the call ends, and the error record core fills when it fails.
 */
internal class CoreCall(val core: CoreProcessor) : AutoCloseable {
    val arena = CoreArena()
    val record: Core.ErrorRecord = arena.allocate(Core.ErrorRecord)
    private val targets = ArrayList<CoreTarget>()

    /** Throws the failure of a call that returned [status], unless OK. */
    fun check(status: Int) {
        if (status != OK) throw core.failure(status, record)
    }

    /** Closes [target] when the call ends. */
    fun closing(target: CoreTarget) {
        targets.add(target)
    }

    override fun close() {
        for (target in targets) target.close()
        arena.close()
    }
}

internal class CoreProcessor(configuration: CoreProcessorConfiguration) : AutoCloseable {
    /** Native memory that lives as long as the processor: its allocator,
     *  its resolver's target and what core keeps a pointer to. */
    val memory = CoreArena()
    private val resolver = configuration.resolver
    private val collationData = configuration.collationData
    private val countingAllocator: Long
    val allocator: Core.Allocator
    private val resolverTarget: CoreTarget
    val processor: Long
    val itemHeap: Long
    val namePool: Long
    private val parameterReader: Long
    private val outputBuffer: Long

    /** The chunk sources the resolver delivered, by the reader state core
     *  hands back: the target's address. */
    private val readers = HashMap<Long, Pair<CoreTarget, ChunkReader>>()

    /** The answers core borrows until it releases them, by the address
     *  of their content. */
    private val answers = HashMap<Long, CoreBlock>()

    /** Why the resolver had no answer, which core borrows. */
    private val noAnswer = memory.allocate(Core.ByteView).also { memory.put(it, "The resolver has no such resource") }

    /** The resolver of the mounted bundle, asked before [resolver]; 0
     *  while none is mounted. */
    private var bundleResolver = 0L

    /** [bundleResolver] as the interface core made of it. */
    private val bundleInterface = Core.ResourceResolver.owned()

    /** How many callbacks run now, one inside another: while any does, it
     *  must not use its processor (D71). */
    private var callbackDepth = 0

    val isInCallback: Boolean get() = callbackDepth > 0

    /** What a callback threw during the current call; rethrown after it. */
    var callbackFailure: Throwable? = null

    init {
        val defaultAllocator = memory.call(Core.DefaultAllocatorFrame).returned
        val countingSlot = memory.allocate(8)
        val made = memory.call(Core.CountingAllocatorCreateFrame) {
            allocator.copyFrom(defaultAllocator)
            this.configuration = memory.allocate(Core.CountingAllocatorConfiguration).apply {
                backingAllocator.copyFrom(defaultAllocator)
                failingAllocationNumber = configuration.failingAllocationNumber
            }.coreAddress
            countingAllocator = countingSlot.address
        }
        if (made.returned != OK) throw SxmlException.outOfMemory()
        countingAllocator = countingSlot.buffer.getLong(0)
        allocator = memory.call(Core.CountingAllocatorAsAllocatorFrame) {
            countingAllocator = this@CoreProcessor.countingAllocator
        }.returned
        resolverTarget = CoreTarget(memory, CoreCallbacks(::answer))
        val features = selectedFeatures(configuration.features)
        val slot = memory.allocate(8)
        var status = memory.call(Core.ProcessorCreateFrame) {
            allocator.copyFrom(this@CoreProcessor.allocator)
            this.configuration = memory.allocate(Core.ProcessorConfiguration).apply {
                allocator.copyFrom(this@CoreProcessor.allocator)
                limits.xmlLimits.maximumEntityExpansionByteCount = MAXIMUM_EXPANSION_BYTE_COUNT
                limits.maximumEvaluationStepCount = configuration.stepLimit
                resourceResolver.state = resolverTarget.address
                resourceResolver.operations = Native.coreOperations(CoreOperations.RESOURCE_RESOLVER)
                clock.copyFrom(memory.call(Core.SystemClockFrame).returned)
                optionalFeatures.optionalFeatures = features.first
                optionalFeatures.optionalFeatureCount = features.second
                sourceLocationPolicy = configuration.locations
            }.coreAddress
            processor = slot.address
        }.returned
        processor = if (status == OK) slot.buffer.getLong(0) else 0
        itemHeap = if (status == OK) memory.call(Core.ProcessorGetItemHeapFrame) { processor = this@CoreProcessor.processor }.returned else 0
        namePool = if (status == OK) memory.call(Core.ProcessorGetNamePoolFrame) { processor = this@CoreProcessor.processor }.returned else 0
        if (status == OK) {
            slot.buffer.putLong(0, 0)
            status = memory.call(Core.SerializationParameterReaderCreateFrame) {
                allocator.copyFrom(this@CoreProcessor.allocator)
                this.configuration = memory.allocate(Core.SerializationParameterReaderConfiguration).apply {
                    allocator.copyFrom(this@CoreProcessor.allocator)
                    itemHeap = this@CoreProcessor.itemHeap
                }.coreAddress
                parameterReader = slot.address
            }.returned
        }
        parameterReader = if (status == OK) slot.buffer.getLong(0) else 0
        if (status == OK) {
            slot.buffer.putLong(0, 0)
            status = memory.call(Core.OutputBufferCreateFrame) {
                allocator.copyFrom(this@CoreProcessor.allocator)
                this.configuration = memory.allocate(Core.OutputBufferConfiguration).apply {
                    allocator.copyFrom(this@CoreProcessor.allocator)
                }.coreAddress
                outputBuffer = slot.address
            }.returned
        }
        outputBuffer = if (status == OK) slot.buffer.getLong(0) else 0
        if (status != OK) {
            destroyParts()
            throw if (status == CoreEnum.Status.OUT_OF_MEMORY) SxmlException.outOfMemory()
            else SxmlException(Status.of(status), "", "", "", "", "", 0, 0)
        }
    }

    /** The features named, in the order of sxml_all_optional_features, as
     *  an array of sxml_optional_feature in [memory] and its count. */
    private fun selectedFeatures(names: Collection<String>): Pair<Long, Long> {
        for (name in names) {
            require(Sxml.features.contains(name)) { "sxml: this library has no optional feature '$name'" }
        }
        val all = memory.call(Core.AllOptionalFeaturesFrame).returned
        val count = all.optionalFeatureCount
        val size = Core.OptionalFeature.sizeOf
        val selected = memory.allocate(maxOf(count, 1L) * size)
        var selectedCount = 0L
        for (index in 0 until count) {
            val feature = Core.OptionalFeature.of(all.optionalFeatures, index)
            if (Sxml.features[index.toInt()] in names) {
                Core.OptionalFeature(selected, selectedCount * size).copyFrom(feature)
                selectedCount += 1
            }
        }
        return selected.address to selectedCount
    }

    /** The allocations not yet released. */
    val liveAllocationCount: Long
        get() = memory.call(Core.CountingAllocatorReadCountsFrame) {
            countingAllocator = this@CoreProcessor.countingAllocator
        }.returned.liveAllocationCount

    /** Forgets the error last raised, which the error record of a failed
     *  call refers to. */
    fun clearRaisedError() {
        memory.call(Core.ItemHeapClearRaisedErrorFrame) { itemHeap = this@CoreProcessor.itemHeap }
    }

    fun releaseSequence(sequence: Core.Sequence) {
        memory.call(Core.SequenceReleaseFrame) { this.sequence.copyFrom(sequence) }
    }

    /** Destroys the processor and returns how many allocations it left. */
    fun destroy(): Long {
        clearRaisedError()
        val leaked = destroyParts()
        memory.close()
        return leaked
    }

    /** Destroys what init made, in reverse; returns the allocations left. */
    private fun destroyParts(): Long {
        if (outputBuffer != 0L) memory.call(Core.OutputBufferDestroyFrame) { outputBuffer = this@CoreProcessor.outputBuffer }
        if (parameterReader != 0L) {
            memory.call(Core.SerializationParameterReaderDestroyFrame) { parameterReader = this@CoreProcessor.parameterReader }
        }
        if (processor != 0L) memory.call(Core.ProcessorDestroyFrame) { processor = this@CoreProcessor.processor }
        mount(0L)
        val leaked = liveAllocationCount
        memory.call(Core.CountingAllocatorDestroyFrame) { countingAllocator = this@CoreProcessor.countingAllocator }
        resolverTarget.close()
        for ((target, reader) in readers.values) {
            target.close()
            runCatching { reader.close() }
        }
        readers.clear()
        answers.clear()
        return leaked
    }

    override fun close() {
        destroy()
    }

    /**
     * Runs [body] as a callback of a call: the processor refuses to be
     * used, and what body throws is kept for the call to rethrow. Returns
     * the status the callback answers core with.
     */
    inline fun callback(body: () -> Unit): Int {
        enterCallback()
        try {
            body()
            return OK
        } catch (thrown: Throwable) {
            if (callbackFailure == null) callbackFailure = thrown
            return CoreEnum.Status.INPUT_OUTPUT_FAILED
        } finally {
            leaveCallback()
        }
    }

    fun enterCallback() {
        callbackDepth += 1
    }

    fun leaveCallback() {
        callbackDepth -= 1
    }

    // ---------------------------------------------------------------- Resolver

    /** Answers the resolver's callbacks: resolve and release. */
    private fun answer(callback: Int, address: Long) {
        when (callback) {
            CoreCallback.RESOURCE_RESOLVER_OPERATIONS_RESOLVE -> {
                val frame = Core.ResourceResolverOperationsResolveFrame.of(address)
                frame.returned = resolve(Core.ResourceRequest.of(frame.request), Core.Resource.of(frame.resource))
            }
            CoreCallback.RESOURCE_RESOLVER_OPERATIONS_RELEASE -> {
                val frame = Core.ResourceResolverOperationsReleaseFrame.of(address)
                val resource = Core.Resource.of(frame.resource)
                val reader = readers.remove(resource.byteReader.state)
                if (reader != null) {
                    reader.first.close()
                    // sxml no longer reads it; a failure to close changes nothing.
                    runCatching { reader.second.close() }
                } else if (answers.remove(resource.content.bytes) == null && bundleResolver != 0L) {
                    // Not an answer of ours: the bundle's.
                    Core.ResourceResolverOperationsReleaseFrame.through(
                        CoreCallback.RESOURCE_RESOLVER_OPERATIONS_RELEASE, bundleInterface.operations,
                    ) {
                        state = bundleInterface.state
                        this.resource = frame.resource
                    }
                }
            }
        }
    }

    /**
     * Mounts [bundle], an sxml_bundle, as the resolver asked first, or
     * unmounts when 0. The caller keeps the bundle open while it is
     * mounted.
     */
    fun mount(bundle: Long) {
        if (bundleResolver != 0L) {
            memory.call(Core.BundleResolverDestroyFrame) { resolver = bundleResolver }
            bundleResolver = 0L
            mountedBundle = 0L
        }
        if (bundle == 0L) return
        calling {
            val slot = arena.allocate(8)
            check(arena.call(Core.BundleResolverCreateFrame) {
                configuration = arena.allocate(Core.BundleResolverConfiguration).apply {
                    allocator.copyFrom(this@CoreProcessor.allocator)
                    this.bundle = bundle
                }.coreAddress
                resolver = slot.address
            }.returned)
            bundleResolver = slot.buffer.getLong(0)
            mountedBundle = bundle
            bundleInterface.copyFrom(arena.call(Core.BundleResolverAsResourceResolverFrame) { resolver = bundleResolver }.returned)
        }
    }

    /** The sxml_bundle mounted now: 0 for none. */
    var mountedBundle = 0L
        private set

    private fun resolve(request: Core.ResourceRequest, resource: Core.Resource): Int {
        if (bundleResolver != 0L) {
            val bundled = Core.ResourceResolverOperationsResolveFrame.through(
                CoreCallback.RESOURCE_RESOLVER_OPERATIONS_RESOLVE, bundleInterface.operations,
            ) {
                state = bundleInterface.state
                this.request = request.coreAddress
                this.resource = resource.coreAddress
            }
            if (bundled.returned != OK || resource.resourceForm != CoreEnum.ResourceForm.NONE) return bundled.returned
        }
        val kind = ResourceKind.of(request.resourceKind)
        val absoluteUri = request.absoluteUri.toByteArray().decodeToString()
        val asked = ResourceRequest(kind, request.uriReference.toByteArray().decodeToString(), absoluteUri)
        var answer: ByteArray? = null
        if (resolver != null) {
            val status = callback {
                when (val found = resolver.resolve(asked)) {
                    null -> {}
                    is Resource.Text -> answer = found.text.encodeToByteArray()
                    is Resource.Bytes -> answer = found.bytes
                    // An XML document is read as it is parsed; the other kinds whole.
                    is Resource.Chunks -> if (kind == ResourceKind.XML_DOCUMENT) {
                        deliverReader(ChunkReader(found), resource)
                        return OK
                    } else {
                        answer = ChunkReader.readWhole(found)
                    }
                }
            }
            if (status != OK) return status
        }
        if (answer == null && kind == ResourceKind.COLLATION_DATA && absoluteUri == DUCET_URI) {
            answer = collationData()
        }
        val bytes = answer
        if (bytes == null) {
            resource.resourceForm = CoreEnum.ResourceForm.NONE
            resource.description.copyFrom(noAnswer)
            return OK
        }
        // Its own block, freed once core releases it.
        val block = CoreBlock.allocate(bytes.size.toLong())
        block.buffer.duplicate().put(bytes)
        resource.resourceForm = CoreEnum.ResourceForm.BYTES
        resource.content.bytes = block.address
        resource.content.byteCount = bytes.size.toLong()
        answers[block.address] = block
        return OK
    }

    /** Hands core a byte reader over [reader], released with the resource. */
    private fun deliverReader(reader: ChunkReader, resource: Core.Resource) {
        val target = CoreTarget(memory, CoreCallbacks { callback, address ->
            check(callback == CoreCallback.BYTE_READER_OPERATIONS_READ)
            val frame = Core.ByteReaderOperationsReadFrame.of(address)
            val reading = Core.ByteReading.of(frame.reading)
            frame.returned = callback {
                val (bytes, isEnd) = reader.read(frame.buffer.byteCount.toInt())
                Native.coreView(frame.buffer.bytes, bytes.size.toLong()).put(bytes)
                reading.byteCount = bytes.size.toLong()
                reading.isEnd = isEnd || bytes.isEmpty()
            }
        })
        readers[target.address] = target to reader
        resource.resourceForm = CoreEnum.ResourceForm.BYTE_READER
        resource.byteReader.state = target.address
        resource.byteReader.operations = Native.coreOperations(CoreOperations.BYTE_READER)
    }

    // ------------------------------------------------------------------ Errors

    /**
     * The failure of a call that returned [status]: what a callback threw,
     * else the error [record] holds, as the shim flattened it. Clears the
     * raised error afterwards, since the exception holds copies.
     */
    fun failure(status: Int, record: Core.ErrorRecord?): Throwable {
        callbackFailure?.let {
            callbackFailure = null
            clearRaisedError()
            return it
        }
        val statusValue = Status.of(status)
        val hasCode = record != null && memory.call(Core.StatusHasErrorRecordFrame) { this.status = status }.returned
        val namespaceUri = if (hasCode) record!!.code.namespaceUri.toByteArray().decodeToString() else ""
        val localName = if (hasCode) record!!.code.localName.toByteArray().decodeToString() else ""
        val prefix = if (hasCode) record!!.code.namespacePrefix.toByteArray().decodeToString() else ""
        val description = record?.diagnostic?.description?.toByteArray()?.decodeToString() ?: ""
        val location = record?.diagnostic?.location
        val exception = SxmlException(
            status = statusValue,
            code = SxmlException.codeOf(namespaceUri, localName, prefix),
            codeNamespaceUri = namespaceUri,
            codeLocalName = localName,
            description = if (statusValue == Status.OUT_OF_MEMORY && description.isEmpty()) "Out of memory" else description,
            sourceName = location?.sourceName?.toByteArray()?.decodeToString() ?: "",
            lineNumber = location?.lineNumber ?: 0,
            columnNumber = location?.columnNumber ?: 0,
        )
        clearRaisedError()
        return exception
    }

    /** Runs [body] as one call: its memory and error record. */
    inline fun <R> calling(body: CoreCall.() -> R): R = CoreCall(this).use { it.body() }

    // ------------------------------------------------------------------- Names

    /** The namespace URI's identifier in the name pool. */
    fun internNamespaceUri(call: CoreCall, namespaceUri: String): Int {
        val identifier = call.arena.allocate(Core.NamespaceUriIdentifier)
        call.check(call.arena.call(Core.NamePoolInternNamespaceUriFrame) {
            namePool = this@CoreProcessor.namePool
            call.arena.put(this.namespaceUri, namespaceUri)
            this.identifier = identifier.coreAddress
        }.returned)
        return identifier.index
    }

    /** The expanded name's identifier in the name pool. */
    fun internName(call: CoreCall, namespaceUri: String, localName: String): Int {
        val uri = internNamespaceUri(call, namespaceUri)
        val identifier = call.arena.allocate(Core.NameIdentifier)
        call.check(call.arena.call(Core.NamePoolInternNameFrame) {
            namePool = this@CoreProcessor.namePool
            request = call.arena.allocate(Core.NameRequest).apply {
                this.namespaceUri.index = uri
                call.arena.put(this.localName, localName)
            }.coreAddress
            this.identifier = identifier.coreAddress
        }.returned)
        return identifier.index
    }

    /** The namespace URI (empty for none) and local name of an interned
     *  name. */
    fun nameParts(call: CoreCall, name: Int): Pair<String, String> {
        val parts = call.arena.allocate(Core.NameParts)
        call.check(call.arena.call(Core.NamePoolGetNamePartsFrame) {
            namePool = this@CoreProcessor.namePool
            identifier.index = name
            this.parts = parts.coreAddress
        }.returned)
        // SXML_NAMESPACE_NONE is 0.
        if (parts.namespaceUri.index == 0) return "" to parts.localName.toByteArray().decodeToString()
        val namespaceUri = call.arena.allocate(Core.ByteView)
        call.check(call.arena.call(Core.NamePoolGetNamespaceUriFrame) {
            namePool = this@CoreProcessor.namePool
            identifier.index = parts.namespaceUri.index
            this.namespaceUri = namespaceUri.coreAddress
        }.returned)
        return namespaceUri.toByteArray().decodeToString() to parts.localName.toByteArray().decodeToString()
    }

    /** An NCName or Q{uri}local, interned. */
    fun internName(call: CoreCall, name: String): Int {
        val (namespaceUri, localName) = splitName(name)
        return internName(call, namespaceUri, localName)
    }

    /** [namespaces], prefix to URI, as an array of sxml_namespace_binding
     *  in the call's memory: its address and count. */
    fun namespaceBindings(call: CoreCall, namespaces: Map<String, String>): Pair<Long, Long> {
        val (address, bindings) = call.arena.array(Core.NamespaceBinding, namespaces.size)
        for ((binding, entry) in bindings.zip(namespaces.entries)) {
            val prefix = call.arena.allocate(Core.NamespacePrefixIdentifier)
            call.check(call.arena.call(Core.NamePoolInternNamespacePrefixFrame) {
                namePool = this@CoreProcessor.namePool
                call.arena.put(namespacePrefix, entry.key)
                identifier = prefix.coreAddress
            }.returned)
            binding.namespacePrefix.index = prefix.index
            binding.namespaceUri.index = internNamespaceUri(call, entry.value)
        }
        return address to namespaces.size.toLong()
    }

    /** [bindings], name (NCName or Q{uri}local) to value, as an array of
     *  sxml_variable_binding in the call's memory: its address and count.
     *  A name without a local name is refused. */
    fun variableBindings(call: CoreCall, bindings: Map<String, Core.Sequence>): Pair<Long, Long> =
        variableBindings(call, bindings.map { (name, value) ->
            val identifier = internName(call, name)
            if (identifier == 0) throw failure(CoreEnum.Status.INVALID_ARGUMENT, null)
            identifier to value
        })

    /** [bindings], interned name to value, as an array of
     *  sxml_variable_binding in the call's memory: its address and count. */
    fun variableBindings(call: CoreCall, bindings: List<Pair<Int, Core.Sequence>>): Pair<Long, Long> {
        val (address, elements) = call.arena.array(Core.VariableBinding, bindings.size)
        for ((element, binding) in elements.zip(bindings)) {
            element.variableName.index = binding.first
            element.value.copyFrom(binding.second)
        }
        return address to bindings.size.toLong()
    }

    // ------------------------------------------------------------------ Values

    /** A value that owns [sequence], copied out of a call's memory. */
    fun value(sequence: Core.Sequence): CoreValue =
        CoreValue(this, Core.Sequence.owned().also { it.copyFrom(sequence) })

    /** A value of its own of [sequence], which core lends for a call. */
    fun retained(call: CoreCall, sequence: Core.Sequence): CoreValue {
        call.arena.call(Core.SequenceRetainFrame) { this.sequence.copyFrom(sequence) }
        return value(sequence)
    }

    /** A value of its own of [item], which core lends for a call. */
    fun retained(call: CoreCall, item: Core.Item): CoreValue =
        retained(call, call.arena.call(Core.SequenceFromItemFrame) { this.item.copyFrom(item) }.returned)

    /** Whether [sequence] has no items; a failure to read it is thrown. */
    fun isEmpty(call: CoreCall, sequence: Core.Sequence): Boolean {
        val emptiness = call.arena.allocate(Core.Emptiness)
        call.check(call.arena.call(Core.SequenceTestEmptinessFrame) {
            this.sequence.copyFrom(sequence)
            errorRecord = call.record.coreAddress
            this.emptiness = emptiness.coreAddress
        }.returned)
        return emptiness.isEmpty
    }

    /** The value of one item, which it takes over. */
    fun valueOf(call: CoreCall, item: Core.Item): CoreValue =
        value(call.arena.call(Core.SequenceFromItemFrame) { this.item.copyFrom(item) }.returned)

    /** Parses an XML document (include/sxml/xml.h) into its document node. */
    fun parse(xml: ByteArray, uri: String): CoreValue = calling {
        val document = arena.allocate(Core.Item)
        check(arena.call(Core.ProcessorParseDocumentFrame) {
            processor = this@CoreProcessor.processor
            request = arena.allocate(Core.XmlParseRequest).apply {
                arena.put(input, xml)
                arena.put(sourceName, uri)
                arena.put(documentUri, uri)
                arena.put(baseUri, uri)
                diagnostic = record.diagnostic.coreAddress
            }.coreAddress
            documentNode = document.coreAddress
        }.returned)
        valueOf(this, document)
    }

    /**
     * An xs:string. Refuses a character that is not an XML 1.1 character
     * (production [2] Char, as fn:codepoints-to-string reads it in F&O
     * 4.0): U+0000, U+FFFE or U+FFFF.
     */
    fun string(text: String): CoreValue = calling {
        if (text.any { it == '\u0000' || it == '\uFFFE' || it == '\uFFFF' }) {
            throw failure(CoreEnum.Status.INVALID_ARGUMENT, null)
        }
        val string = arena.allocate(Core.String)
        check(arena.call(Core.StringFromUtf8Frame) {
            arena.put(utf8, text)
            this.string = string.coreAddress
        }.returned)
        val item = arena.allocate(Core.Item)
        check(arena.call(Core.AtomicItemMakeFrame) {
            itemHeap = this@CoreProcessor.itemHeap
            request = arena.allocate(Core.AtomicItemRequest).apply {
                type.copyFrom(builtinType(arena, CoreEnum.BuiltinType.TYPE_XS_STRING))
                datum.datumKind = CoreEnum.DatumKind.STRING
                datum.datumDetails.string.copyFrom(string)
            }.coreAddress
            this.item = item.coreAddress
        }.returned)
        valueOf(this, item)
    }

    fun builtinType(arena: CoreArena, type: Int): Core.TypeIdentifier =
        arena.call(Core.BuiltinTypeIdentifierFrame) { builtinType = type }.returned

    // --------------------------------------------------------------------- XPath

    fun declareVariables(arena: CoreArena, names: IntArray, view: Core.VariableDeclarationView) {
        val (address, declarations) = arena.array(Core.VariableDeclaration, names.size)
        val item = builtinType(arena, CoreEnum.BuiltinType.TYPE_ITEM)
        declarations.forEachIndexed { index, declaration ->
            declaration.variableName.index = names[index]
            declaration.declaredType.itemType.copyFrom(item)
            declaration.declaredType.occurrence = CoreEnum.Occurrence.ZERO_OR_MORE
        }
        view.variableDeclarations = address
        view.variableDeclarationCount = names.size.toLong()
    }

    /** Compiles an XPath 4.0 expression whose external variables, of type
     *  item()*, are [variables] (NCNames or Q{uri}local). */
    fun compile(expression: String, variables: List<String>, namespaces: Map<String, String>, baseUri: String): CoreExpression =
        calling {
            val names = IntArray(variables.size) { index -> internName(this, variables[index]) }
            val (bindings, bindingCount) = namespaceBindings(this, namespaces)
            val slot = arena.allocate(8)
            check(arena.call(Core.XpathExpressionCreateFrame) {
                allocator.copyFrom(this@CoreProcessor.allocator)
                configuration = arena.allocate(Core.XpathExpressionConfiguration).apply {
                    processor = this@CoreProcessor.processor
                    arena.put(expressionText, expression)
                    arena.put(sourceName, "expression")
                    staticContext.namespaceBindings.namespaceBindings = bindings
                    staticContext.namespaceBindings.namespaceBindingCount = bindingCount
                    arena.put(staticContext.staticBaseUri, baseUri)
                    declareVariables(arena, names, staticContext.variableDeclarations)
                    errorRecord = record.coreAddress
                }.coreAddress
                this.expression = slot.address
            }.returned)
            CoreExpression(this@CoreProcessor, slot.buffer.getLong(0), names)
        }

    /** Evaluates [expression]: [context] null for an absent focus; a null
     *  value leaves its variable unbound (XPDY0002). */
    fun evaluate(expression: CoreExpression, context: Core.Sequence?, values: List<Core.Sequence?>): CoreValue = calling {
        val bound = expression.variableNames.toList().zip(values).mapNotNull { (name, value) -> value?.let { name to it } }
        val (bindings, bindingCount) = variableBindings(this, bound)
        val result = arena.allocate(Core.Sequence)
        check(arena.call(Core.XpathExpressionEvaluateFrame) {
            this.expression = expression.expression
            request = arena.allocate(Core.XpathEvaluationRequest).apply {
                if (context != null) {
                    dynamicContext.hasContextValue = true
                    dynamicContext.contextValue.copyFrom(context)
                }
                dynamicContext.variableBindings.variableBindings = bindings
                dynamicContext.variableBindings.variableBindingCount = bindingCount
                errorRecord = record.coreAddress
            }.coreAddress
            this.result = result.coreAddress
        }.returned)
        value(result)
    }

    // ------------------------------------------------------------ Serialization

    /**
     * Serializes [value] (Serialization 4.0): by the adaptive method
     * without [options], else as fn:serialize does with them (method xml
     * unless they name another). Returns the bytes, or, with [output],
     * writes them there in chunks and returns none.
     */
    fun serialize(value: Core.Sequence, options: Core.Sequence?, output: ChunkedOutput?): ByteArray = calling {
        val request = arena.allocate(Core.SerializationRequest)
        request.value.copyFrom(value)
        request.errorRecord = record.coreAddress
        request.serializationParameters.serializationMethod = CoreEnum.SerializationMethod.ADAPTIVE
        if (options != null) {
            check(readSerializationParameters(this, options, request.serializationParameters))
        }
        writing(this, output) { stream ->
            arena.call(Core.SerializeSequenceFrame) {
                itemHeap = this@CoreProcessor.itemHeap
                this.request = request.coreAddress
                outputStream.copyFrom(stream)
            }.returned
        }
    }

    /** Reads [options], a map or an output:serialization-parameters
     *  element as fn:serialize takes them, into [parameters]; returns the
     *  status. */
    fun readSerializationParameters(call: CoreCall, options: Core.Sequence, parameters: Core.SerializationParameters): Int =
        call.arena.call(Core.SerializationParameterReaderReadFrame) {
            parameterReader = this@CoreProcessor.parameterReader
            request = call.arena.allocate(Core.SerializationParameterReadRequest).apply {
                this.options.copyFrom(options)
                errorRecord = call.record.coreAddress
            }.coreAddress
            this.parameters = parameters.coreAddress
        }.returned

    /**
     * Runs [body] with an output stream: the processor's output buffer
     * without [output], whose bytes it returns; else a stream that hands
     * [output] the bytes, which it flushes at the end. Throws the call's
     * failure.
     */
    fun writing(call: CoreCall, output: ChunkedOutput?, body: (Core.OutputStream) -> Int): ByteArray {
        if (output == null) {
            call.arena.call(Core.OutputBufferClearFrame) { outputBuffer = this@CoreProcessor.outputBuffer }
            val stream = call.arena.call(Core.OutputBufferAsOutputStreamFrame) {
                outputBuffer = this@CoreProcessor.outputBuffer
            }.returned
            call.check(body(stream))
            return call.arena.call(Core.OutputBufferGetBytesFrame) {
                outputBuffer = this@CoreProcessor.outputBuffer
            }.returned.toByteArray()
        }
        streaming(call.arena, output::write) { stream ->
            var status = body(stream)
            if (status == OK) status = callback { output.flush() }
            call.check(status)
        }
        return ByteArray(0)
    }

    /** Runs [body] with an output stream whose writes go to [write], as
     *  callbacks of the call. */
    fun <R> streaming(arena: CoreArena, write: (ByteArray) -> Unit, body: (Core.OutputStream) -> R): R =
        CoreTarget(arena, CoreCallbacks { _, address ->
            val frame = Core.OutputStreamOperationsWriteFrame.of(address)
            frame.returned = callback { write(frame.bytes.toByteArray()) }
        }).use { target ->
            body(arena.allocate(Core.OutputStream).apply {
                state = target.address
                operations = Native.coreOperations(CoreOperations.OUTPUT_STREAM)
            })
        }

    /**
     * A trace sink that adds each trace event to [results] as a MESSAGE
     * side result: xsl:message and failed xsl:assert written by the text
     * method, as sxml transform writes them (XSLT 4.0, 23.1: the message
     * is a document node, its string value is what to show), fn:trace and
     * fn:message by the adaptive method (F&O 4.0, "fn:trace": the format
     * is implementation-dependent), the label in code. A message that
     * cannot be written is kept as far as it goes; the call goes on.
     */
    fun traceSink(call: CoreCall, results: MutableList<SideResult>): Core.TraceSink {
        val target = CoreTarget(call.arena, CoreCallbacks { _, address ->
            val frame = Core.TraceSinkOperationsReceiveFrame.of(address)
            val event = Core.TraceEvent.of(frame.event)
            val isXsltMessage = event.traceEventKind == CoreEnum.TraceEventKind.XSLT_MESSAGE
            frame.returned = callback {
                val text = java.io.ByteArrayOutputStream()
                CoreArena().use { arena ->
                    val request = arena.allocate(Core.SerializationRequest)
                    request.value.copyFrom(event.value)
                    request.serializationParameters.serializationMethod =
                        if (isXsltMessage) CoreEnum.SerializationMethod.TEXT else CoreEnum.SerializationMethod.ADAPTIVE
                    request.errorRecord = arena.allocate(Core.ErrorRecord).coreAddress
                    streaming(arena, text::write) { stream ->
                        arena.call(Core.SerializeSequenceFrame) {
                            itemHeap = this@CoreProcessor.itemHeap
                            this.request = request.coreAddress
                            outputStream.copyFrom(stream)
                        }
                    }
                }
                results.add(
                    SideResult(
                        kind = SideResult.MESSAGE,
                        uri = event.location.sourceName.toByteArray().decodeToString(),
                        text = text.toByteArray().decodeToString(),
                        code = (if (isXsltMessage) event.errorCode.localName else event.label).toByteArray().decodeToString(),
                        first = null,
                        second = null,
                        lineNumber = event.location.lineNumber,
                        columnNumber = event.location.columnNumber,
                        isTerminating = event.isTerminating,
                    ),
                )
            }
        })
        call.closing(target)
        return call.arena.allocate(Core.TraceSink).apply {
            state = target.address
            operations = Native.coreOperations(CoreOperations.TRACE_SINK)
        }
    }
}
