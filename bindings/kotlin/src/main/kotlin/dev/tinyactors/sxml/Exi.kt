package dev.tinyactors.sxml

/** Fidelity options for EXI encoding and decoding (W3C EXI 1.0, 5.4). */
data class ExiPreserve(
    val comments: Boolean = false,
    val processingInstructions: Boolean = false,
    val dtd: Boolean = false,
    val prefixes: Boolean = false,
    val lexicalValues: Boolean = false,
)

/**
 * Options shared by [Processor.encodeExi] and [Processor.parseExi]
 * (`sxml_host_exi_options` in bindings/host/sxml_host.h).
 * [ExiAlignment] is generated in Generated.kt.
 */
data class ExiOptions(
    val alignment: ExiAlignment = ExiAlignment.BIT_PACKED,
    val preserve: ExiPreserve = ExiPreserve(),
    val fragment: Boolean = false,
    val strict: Boolean = false,
    val selfContained: Boolean = false,
    val blockSize: Int? = null,
    val valueMaxLength: Int? = null,
    val valuePartitionCapacity: Int? = null,
    val schema: Schema? = null,
)

/** Additional EXI header and Canonical EXI options for [Processor.encodeExi]. */
data class ExiEncodeOptions(
    val options: ExiOptions = ExiOptions(),
    val cookie: Boolean = false,
    val includeOptions: Boolean = false,
    val canonical: Boolean = false,
    val includeSchemaId: Boolean = false,
    val omitOptionsDocument: Boolean = false,
    val utcTime: Boolean = false,
    val selfContainedNames: List<String> = emptyList(),
)

/** [options] as core's, in [arena]; the schema they name is passed apart. */
private fun coreExiOptions(arena: CoreArena, options: ExiOptions): Core.ExiOptions =
    arena.allocate(Core.ExiOptions).apply {
        alignment = options.alignment.ordinal
        fidelity.preservesComments = options.preserve.comments
        fidelity.preservesProcessingInstructions = options.preserve.processingInstructions
        fidelity.preservesDtd = options.preserve.dtd
        fidelity.preservesPrefixes = options.preserve.prefixes
        fidelity.preservesLexicalValues = options.preserve.lexicalValues
        isFragment = options.fragment
        isStrict = options.strict
        allowsSelfContained = options.selfContained
        options.blockSize?.let {
            hasBlockSize = true
            blockSize = it
        }
        options.valueMaxLength?.let {
            hasValueMaxLength = true
            valueMaxLength = it
        }
        options.valuePartitionCapacity?.let {
            hasValuePartitionCapacity = true
            valuePartitionCapacity = it
        }
        schemaIdentifier.schemaIdentifierKind = CoreEnum.ExiSchemaIdentifierKind.EXI_SCHEMA_IDENTIFIER_ABSENT
    }

/** The compiled schema [options] name, 0 for none, checked to be of [processor]. */
private fun exiSchema(processor: Processor, options: ExiOptions): Long {
    val schema = options.schema ?: return 0
    require(schema.processor === processor) { "sxml: schema belongs to a different processor" }
    return schema.schema().schema
}

private fun invalidArgument(description: String) =
    SxmlException(Status.INVALID_ARGUMENT, "", "", "", description, "", 0, 0)

/** One name of selfContainedNames: an NCName in no namespace or an EQName
 *  Q{uri}local. */
private fun selfContainedName(core: CoreProcessor, call: CoreCall, name: String): Int {
    var namespaceUri = ""
    var localName = name
    if (name.length > 2 && name.startsWith("Q{")) {
        val close = name.indexOf('}', 2)
        if (close < 0) {
            localName = ""
        } else {
            namespaceUri = name.substring(2, close)
            localName = name.substring(close + 1)
        }
    }
    if (localName.isEmpty() || ':' in localName || '{' in localName) {
        throw invalidArgument("a self-contained element is named by an NCName or Q{uri}local")
    }
    return core.internName(call, namespaceUri, localName)
}

internal fun encodeExiWith(processor: Processor, node: Value, encode: ExiEncodeOptions): ByteArray =
    synchronized(processor.state) {
        val state = processor.state
        state.enter()
        processor.checkOwn(node)
        val options = encode.options
        val schema = exiSchema(processor, options)
        val core = state.processor
        core.calling {
            // The encoder takes one document or element node (exi.h).
            val count = arena.allocate(8)
            check(arena.call(Core.SequenceCountFrame) {
                sequence.copyFrom(node.sequence())
                errorRecord = record.coreAddress
                itemCount = count.address
            }.returned)
            val root = if (count.buffer.getLong(0) == 1L) core.firstNode(this, node.sequence()) else null
            val description = arena.allocate(Core.NodeDescription)
            if (root == null || arena.call(Core.NodeDescribeFrame) {
                    this.node.copyFrom(root)
                    this.description = description.coreAddress
                }.returned != CoreEnum.Status.OK ||
                (description.nodeKind != CoreEnum.NodeKind.DOCUMENT && description.nodeKind != CoreEnum.NodeKind.ELEMENT)
            ) {
                throw invalidArgument("EXI encodes one document or element node")
            }
            val (names, elements) = arena.array(Core.NameIdentifier, encode.selfContainedNames.size)
            for ((element, name) in elements.zip(encode.selfContainedNames)) element.index = selfContainedName(core, this, name)
            val slot = arena.allocate(8)
            check(arena.call(Core.ExiEncoderCreateFrame) {
                allocator.copyFrom(core.allocator)
                configuration = arena.allocate(Core.ExiEncoderConfiguration).apply { allocator.copyFrom(core.allocator) }.coreAddress
                encoder = slot.address
            }.returned)
            val encoder = slot.buffer.getLong(0)
            try {
                core.writing(this, null) { stream ->
                    arena.call(Core.ExiEncoderEncodeFrame) {
                        this.encoder = encoder
                        request = arena.allocate(Core.ExiEncodeRequest).apply {
                            this.root.copyFrom(root)
                            this.options = coreExiOptions(arena, options).coreAddress
                            this.schema = schema
                            headerOptions.includesCookie = encode.cookie
                            headerOptions.includesOptions = encode.includeOptions
                            headerOptions.includesSchemaIdentifier = encode.includeSchemaId
                            canonicalization.isCanonical = encode.canonical
                            canonicalization.omitsOptionsDocument = encode.omitOptionsDocument
                            canonicalization.usesUtcTime = encode.utcTime
                            selfContainedElements.elementNames = names
                            selfContainedElements.elementNameCount = encode.selfContainedNames.size.toLong()
                            diagnostic = record.diagnostic.coreAddress
                        }.coreAddress
                        outputStream.copyFrom(stream)
                    }.returned
                }
            } finally {
                arena.call(Core.ExiEncoderDestroyFrame) { this.encoder = encoder }
            }
        }
    }

internal fun parseExiWith(
    processor: Processor,
    data: ByteArray,
    uri: String?,
    options: ExiOptions,
): Value = synchronized(processor.state) {
    val state = processor.state
    state.enter()
    val schema = exiSchema(processor, options)
    val core = state.processor
    val document = core.calling {
        val node = arena.allocate(Core.Item)
        check(arena.call(Core.ProcessorParseExiDocumentFrame) {
            this.processor = core.processor
            request = arena.allocate(Core.ExiDecodeRequest).apply {
                arena.put(input, data)
                this.options = coreExiOptions(arena, options).coreAddress
                this.schema = schema
                arena.put(documentUri, uri ?: "")
                arena.put(baseUri, uri ?: "")
                diagnostic = record.diagnostic.coreAddress
            }.coreAddress
            documentNode = node.coreAddress
        }.returned)
        core.valueOf(this, node)
    }
    Value(processor, document)
}
