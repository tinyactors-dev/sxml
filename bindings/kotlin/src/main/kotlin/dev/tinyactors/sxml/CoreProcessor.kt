package dev.tinyactors.sxml

/*
 * A processor over core alone (D342, D343): everything the host shim did
 * for a processor, written in Kotlin over sxml_call. It owns a counting
 * allocator, the core processor, the resolver core calls back, and the
 * native memory those keep; values are owned sequences; a failure is the
 * error record core filled, read into an SxmlException.
 *
 * Every call holds the caller's lock (D35); the resolver runs inside a
 * call on the calling thread.
 */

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

internal class CoreProcessor(configuration: CoreProcessorConfiguration) : AutoCloseable {
    /** Native memory that lives as long as the processor: its allocator,
     *  its resolver's target and what core keeps a pointer to. */
    private val memory = CoreArena()
    private val resolver = configuration.resolver
    private val collationData = configuration.collationData
    private val countingAllocator: Long
    val allocator: Core.Allocator
    private val resolverTarget: CoreTarget
    val processor: Long

    /** The chunk sources the resolver delivered, by the reader state core
     *  hands back: the target's address. */
    private val readers = HashMap<Long, Pair<CoreTarget, ChunkReader>>()

    /** The answers core borrows until it releases them, by the address
     *  of their content. */
    private val answers = HashMap<Long, CoreBlock>()

    /** True while the resolver runs: it must not use its processor (D71). */
    var isInCallback = false
        private set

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
        check(made.returned == CoreEnum.Status.OK) { "sxml: no memory for a processor" }
        countingAllocator = countingSlot.buffer.getLong(0)
        allocator = memory.call(Core.CountingAllocatorAsAllocatorFrame) {
            countingAllocator = this@CoreProcessor.countingAllocator
        }.returned
        resolverTarget = CoreTarget(memory, CoreCallbacks(::answer))
        val features = selectedFeatures(configuration.features)
        val processorSlot = memory.allocate(8)
        val create = memory.call(Core.ProcessorCreateFrame) {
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
            processor = processorSlot.address
        }
        if (create.returned != CoreEnum.Status.OK) {
            resolverTarget.close()
            memory.call(Core.CountingAllocatorDestroyFrame) { countingAllocator = this@CoreProcessor.countingAllocator }
            throw if (create.returned == CoreEnum.Status.OUT_OF_MEMORY) SxmlException.outOfMemory()
            else SxmlException(Status.of(create.returned), "", "", "", "", "", 0, 0)
        }
        processor = processorSlot.buffer.getLong(0)
    }

    /** The features named, in the order of sxml_all_optional_features, as
     *  an array of sxml_optional_feature in [memory] and its count. */
    private fun selectedFeatures(names: Collection<String>): Pair<Long, Long> {
        val all = memory.call(Core.AllOptionalFeaturesFrame).returned
        val count = all.optionalFeatureCount
        val size = Core.OptionalFeature.sizeOf
        val selected = memory.allocate(maxOf(count, 1L) * size)
        var selectedCount = 0L
        for (index in 0 until count) {
            val feature = Core.OptionalFeature.of(all.optionalFeatures + index * size)
            val name = memory.call(Core.OptionalFeatureGetNameFrame) { this.feature.copyFrom(feature) }
                .returned.toByteArray().decodeToString()
            if (name in names) {
                Core.OptionalFeature(selected, selectedCount * size).copyFrom(feature)
                selectedCount += 1
            }
        }
        for (name in names) {
            require(Sxml.features.contains(name)) { "sxml: this library has no optional feature '$name'" }
        }
        return selected.address to selectedCount
    }

    /** The allocations not yet released. */
    val liveAllocationCount: Long
        get() = memory.call(Core.CountingAllocatorReadCountsFrame) {
            countingAllocator = this@CoreProcessor.countingAllocator
        }.returned.liveAllocationCount

    val itemHeap: Long
        get() = memory.call(Core.ProcessorGetItemHeapFrame) { processor = this@CoreProcessor.processor }.returned

    /** Forgets the error last raised, which the error record of a failed
     *  call refers to. */
    fun clearRaisedError() {
        memory.call(Core.ItemHeapClearRaisedErrorFrame) { itemHeap = this@CoreProcessor.itemHeap }
    }

    /** Destroys the processor and returns how many allocations it left. */
    fun destroy(): Long {
        clearRaisedError()
        memory.call(Core.ProcessorDestroyFrame) { processor = this@CoreProcessor.processor }
        val leaked = liveAllocationCount
        memory.call(Core.CountingAllocatorDestroyFrame) { countingAllocator = this@CoreProcessor.countingAllocator }
        resolverTarget.close()
        for ((target, _) in readers.values) target.close()
        readers.clear()
        answers.clear()
        memory.close()
        return leaked
    }

    override fun close() {
        destroy()
    }

    // ---------------------------------------------------------------- Resolver

    /** What the resolver threw during the current call; rethrown after it. */
    var callbackFailure: Throwable? = null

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
                answers.remove(resource.content.bytes)
                readers.remove(resource.byteReader.state)?.let { (target, reader) ->
                    target.close()
                    reader.close()
                }
            }
        }
    }

    private fun resolve(request: Core.ResourceRequest, resource: Core.Resource): Int {
        val kind = ResourceKind.of(request.resourceKind)
        val absoluteUri = request.absoluteUri.toByteArray().decodeToString()
        val asked = ResourceRequest(kind, request.uriReference.toByteArray().decodeToString(), absoluteUri)
        var answer: ByteArray? = null
        if (resolver != null) {
            isInCallback = true
            try {
                when (val found = resolver.resolve(asked)) {
                    null -> {}
                    is Resource.Text -> answer = found.text.encodeToByteArray()
                    is Resource.Bytes -> answer = found.bytes
                    // An XML document is read as it is parsed; the other kinds whole.
                    is Resource.Chunks -> if (kind == ResourceKind.XML_DOCUMENT) {
                        deliverReader(ChunkReader(found), resource)
                        return CoreEnum.Status.OK
                    } else {
                        answer = ChunkReader.readWhole(found)
                    }
                }
            } catch (thrown: Throwable) {
                if (callbackFailure == null) callbackFailure = thrown
                return CoreEnum.Status.INPUT_OUTPUT_FAILED
            } finally {
                isInCallback = false
            }
        }
        if (answer == null && kind == ResourceKind.COLLATION_DATA && absoluteUri == DUCET_URI) {
            answer = collationData()
        }
        if (answer == null) {
            resource.resourceForm = CoreEnum.ResourceForm.NONE
            memory.put(resource.description, "The resolver has no such resource")
            return CoreEnum.Status.OK
        }
        val block = memory.allocate(answer.size.toLong())
        block.buffer.duplicate().put(answer)
        resource.resourceForm = CoreEnum.ResourceForm.BYTES
        resource.content.bytes = block.address
        resource.content.byteCount = answer.size.toLong()
        answers[block.address] = block
        return CoreEnum.Status.OK
    }

    /** Hands core a byte reader over [reader], released with the resource. */
    private fun deliverReader(reader: ChunkReader, resource: Core.Resource) {
        val target = CoreTarget(memory, CoreCallbacks { callback, address ->
            check(callback == CoreCallback.BYTE_READER_OPERATIONS_READ)
            val frame = Core.ByteReaderOperationsReadFrame.of(address)
            val reading = Core.ByteReading.of(frame.reading)
            isInCallback = true
            try {
                val (bytes, isEnd) = reader.read(frame.buffer.byteCount.toInt())
                Native.coreView(frame.buffer.bytes, bytes.size.toLong()).put(bytes)
                reading.byteCount = bytes.size.toLong()
                reading.isEnd = isEnd || bytes.isEmpty()
                frame.returned = CoreEnum.Status.OK
            } catch (thrown: Throwable) {
                if (callbackFailure == null) callbackFailure = thrown
                frame.returned = CoreEnum.Status.INPUT_OUTPUT_FAILED
            } finally {
                isInCallback = false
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
        val hasCode = record != null && (status == CoreEnum.Status.STATIC_ERROR ||
            status == CoreEnum.Status.DYNAMIC_ERROR || status == CoreEnum.Status.TYPE_ERROR)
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
}
