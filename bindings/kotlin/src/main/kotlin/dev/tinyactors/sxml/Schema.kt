package dev.tinyactors.sxml

/** A schema document to compile: its text, or a URI the resolver is asked
 *  for ([ResourceKind.SCHEMA_DOCUMENT]). */
sealed class SchemaDocument {
    /** A document's text (UTF-8, or bytes in the encoding it declares),
     *  with its URI, against which its includes and imports resolve. */
    class Text(val bytes: ByteArray, val uri: String? = null) : SchemaDocument() {
        constructor(text: String, uri: String? = null) : this(text.encodeToByteArray(), uri)
    }

    /** A document by URI reference, resolved against the base URI. */
    class Resolved(val uri: String) : SchemaDocument()
}

/** One error of a compilation or validation (XSD 1.1 Part 1, appendix C).
 *  [ValidationMode] and [Validity] are generated in Generated.kt.
 *
 * @property code the constraint name, such as `cvc-complex-type.2.4`.
 * @property sourceName the schema document's URI, or the instance's. */
data class SchemaReport(
    val code: String,
    val description: String,
    val sourceName: String,
    val lineNumber: Int,
    val columnNumber: Int,
)

/** What a validation found. Closing it closes [document]. */
class ValidationResult internal constructor(
    val validity: Validity,
    /** Every error found, in order; empty when valid. */
    val reports: List<SchemaReport>,
    /** Unless invalid: the validated copy, its elements and attributes
     *  annotated with their types (XDM 4.0, 3.3). */
    val document: Value?,
) : AutoCloseable {
    override fun close() {
        document?.close()
    }
}

/** A schema that does not compile: every error, with the first as the
 *  exception's own code, description and location. */
class SchemaException internal constructor(error: SxmlException, val reports: List<SchemaReport>) :
    SxmlException(
        error.status,
        error.code,
        error.codeNamespaceUri,
        error.codeLocalName,
        error.description,
        error.sourceName,
        error.lineNumber,
        error.columnNumber,
    )

/**
 * A compiled XSD 1.1 schema (include/sxml/schema.h), validating many
 * documents. [Processor.compileSchema] makes it.
 *
 * Golden file: the Schema class of bindings/javascript/src/index.ts.
 */
class Schema internal constructor(val processor: Processor, schema: CoreSchema) : AutoCloseable {
    private val native = NativeHandle(this, processor, schema, "schema")

    /**
     * Validates a document or element node of this processor (XSD 1.1
     * Part 1, 5.2). An invalid node is not an exception: see the result's
     * validity and reports.
     *
     * @param type validate the root against this type of the schema
     *   instead, by NCName or Q{uri}local.
     */
    fun validate(node: Value, mode: ValidationMode = ValidationMode.STRICT, type: String? = null): ValidationResult =
        validateInput(node, null, ValidationOptions(mode, type, null))

    /** Validates XML text, parsed and validated in one pass so that the
     *  reports have its lines and columns; [uri] is its document URI. Text
     *  that is not well-formed throws, as [Processor.parse] does. */
    fun validate(
        text: String,
        mode: ValidationMode = ValidationMode.STRICT,
        type: String? = null,
        uri: String? = null,
    ): ValidationResult = validateInput(null, text.encodeToByteArray(), ValidationOptions(mode, type, uri))

    /** Validates an XML document in the encoding it declares, as the text
     *  overload does. */
    fun validate(
        bytes: ByteArray,
        mode: ValidationMode = ValidationMode.STRICT,
        type: String? = null,
        uri: String? = null,
    ): ValidationResult = validateInput(null, bytes, ValidationOptions(mode, type, uri))

    /** Releases the schema. Idempotent. */
    override fun close() = native.close()

    internal fun schema(): CoreSchema = native.get()

    private class ValidationOptions(val mode: ValidationMode, val type: String?, val uri: String?)

    private fun validateInput(node: Value?, text: ByteArray?, options: ValidationOptions): ValidationResult =
        synchronized(processor.state) {
            val state = processor.state
            state.enter()
            val schema = native.get()
            if (node != null) {
                processor.checkOwn(node)
            }
            val reports = ArrayList<SchemaReport>()
            val (validity, document) = state.processor.validate(
                schema,
                CoreValidation(node?.sequence(), text, options.uri ?: "", options.mode.ordinal, options.type),
                reports,
            )
            ValidationResult(Validity.of(validity), reports, document?.let { Value(processor, it) })
        }
}

/** A compiled schema. */
internal class CoreSchema(private val core: CoreProcessor, val schema: Long) : CoreOwned {
    override fun release() {
        core.memory.call(Core.SchemaDestroyFrame) { schema = this@CoreSchema.schema }
    }
}

/**
 * A report sink that adds each report to [reports]; the compilation or
 * validation goes on (schema.h, "report sink"). With [prefixed], the code
 * is the error code's lexical QName, as stylesheet and Schematron
 * compilations report it; otherwise its local name, the constraint name.
 */
internal fun CoreProcessor.reportSink(call: CoreCall, reports: MutableList<SchemaReport>, prefixed: Boolean): Core.SchemaReportSink {
    val target = CoreTarget(call.arena, CoreCallbacks { _, address ->
        val frame = Core.SchemaReportSinkOperationsReceiveFrame.of(address)
        val report = Core.SchemaReport.of(frame.report)
        frame.returned = callback { reports.add(schemaReport(report.code, report.description, report.location, prefixed)) }
    })
    call.closing(target)
    return call.arena.allocate(Core.SchemaReportSink).apply {
        state = target.address
        operations = Native.coreOperations(CoreOperations.SCHEMA_REPORT_SINK)
    }
}

private fun schemaReport(code: Core.ErrorCode, description: Core.ByteView, location: Core.SourceLocation, prefixed: Boolean): SchemaReport {
    val localName = code.localName.toByteArray().decodeToString()
    val prefix = if (prefixed) code.namespacePrefix.toByteArray().decodeToString() else ""
    return SchemaReport(
        code = if (prefix.isNotEmpty() && localName.isNotEmpty()) "$prefix:$localName" else localName,
        description = description.toByteArray().decodeToString(),
        sourceName = location.sourceName.toByteArray().decodeToString(),
        lineNumber = location.lineNumber,
        columnNumber = location.columnNumber,
    )
}

/** An error that stopped a call before the sink saw any report (a
 *  document that is not a schema document at all, schema.h): a report
 *  too, so the list is never empty for a failure with a code. */
internal fun reportUnseenError(record: Core.ErrorRecord, reports: MutableList<SchemaReport>, prefixed: Boolean) {
    if (reports.isEmpty() && record.code.localName.byteCount != 0L) {
        reports.add(schemaReport(record.code, record.diagnostic.description, record.diagnostic.location, prefixed))
    }
}

/** Compiles the schema [documents] (XSD 1.1 Part 1, 4.2, 4.3); every
 *  report goes to [reports], and the first is also the failure. */
internal fun CoreProcessor.compileSchema(documents: List<SchemaDocument>, baseUri: String, reports: MutableList<SchemaReport>): CoreSchema =
    calling {
        val (address, elements) = arena.array(Core.SchemaDocument, documents.size)
        for ((element, document) in elements.zip(documents)) {
            when (document) {
                is SchemaDocument.Text -> {
                    element.documentSource = CoreEnum.SchemaDocumentSource.TEXT
                    arena.put(element.documentText, document.bytes)
                    arena.put(element.documentUri, document.uri ?: "")
                }
                is SchemaDocument.Resolved -> {
                    element.documentSource = CoreEnum.SchemaDocumentSource.RESOLVED
                    arena.put(element.documentUri, document.uri)
                }
            }
        }
        val slot = arena.allocate(8)
        val status = arena.call(Core.SchemaCreateFrame) {
            allocator.copyFrom(this@compileSchema.allocator)
            configuration = arena.allocate(Core.SchemaConfiguration).apply {
                processor = this@compileSchema.processor
                schemaDocuments.schemaDocuments = address
                schemaDocuments.schemaDocumentCount = documents.size.toLong()
                arena.put(this.baseUri, baseUri)
                reportSink.copyFrom(reportSink(this@calling, reports, false))
                errorRecord = record.coreAddress
            }.coreAddress
            schema = slot.address
        }.returned
        if (status != CoreEnum.Status.OK) reportUnseenError(record, reports, false)
        check(status)
        CoreSchema(this@compileSchema, slot.buffer.getLong(0))
    }

/** One validation: a document or element [node], or XML [text] with its
 *  document URI; [type] a type of the schema to validate the root against. */
internal class CoreValidation(
    val node: Core.Sequence?,
    val text: ByteArray?,
    val documentUri: String,
    val mode: Int,
    val type: String?,
)

/** As sxml validate: entity expansion is bounded, nesting is not. */
private const val VALIDATION_EXPANSION_BYTE_COUNT = 4L * 1024 * 1024

/**
 * Validates [validation]'s node or text and returns the validity and,
 * unless invalid, the validated copy (Part 1, 5.2; XDM 4.0, 3.3:
 * annotated). Every report goes to [reports]. Throws when validation
 * failed: text that is not well-formed, a node of another kind, a type the
 * schema does not have, a limit, out of memory.
 *
 * It makes the arena tree the validated copy goes to and the validator
 * that feeds it, as sxml_schema_validate_node does, keeping the validator
 * for its outcome (valid, invalid or not known; Part 1, 3.3.5.1), which
 * that function does not give.
 */
internal fun CoreProcessor.validate(schema: CoreSchema, validation: CoreValidation, reports: MutableList<SchemaReport>): Pair<Int, CoreValue?> =
    calling {
        var arenaTree = 0L
        var validator = 0L
        var parser = 0L
        var baseUri: Core.Sequence? = null
        var tree = 0L
        try {
            fun start(keepsLocations: Boolean, baseUriText: ByteArray) {
                val governingType = arena.allocate(Core.TypeIdentifier)
                governingType.copyFrom(builtinType(arena, CoreEnum.BuiltinType.TYPE_NONE))
                if (validation.type != null) {
                    val name = internName(this, validation.type)
                    if (name != 0 && !arena.call(Core.SchemaFindTypeFrame) {
                            this.schema = schema.schema
                            typeName.index = name
                            type = governingType.coreAddress
                        }.returned
                    ) {
                        throw SxmlException(Status.INVALID_ARGUMENT, "", "", "", "The schema has no type of that name", "", 0, 0)
                    }
                }
                // As sxml_processor_parse_document's trees: destroyed with
                // the last reference (D39).
                val treeSlot = arena.allocate(8)
                check(arena.call(Core.ArenaTreeCreateFrame) {
                    allocator.copyFrom(this@validate.allocator)
                    configuration = arena.allocate(Core.ArenaTreeConfiguration).apply {
                        allocator.copyFrom(this@validate.allocator)
                        itemHeap = this@validate.itemHeap
                        this.keepsLocations = keepsLocations
                        duplicateAttributePolicy = CoreEnum.DuplicateAttributePolicy.REJECT
                        isDestroyedWhenUnreferenced = true
                        arena.put(this.baseUri, baseUriText)
                    }.coreAddress
                    this.arenaTree = treeSlot.address
                }.returned)
                arenaTree = treeSlot.buffer.getLong(0)
                val validatorSlot = arena.allocate(8)
                check(arena.call(Core.SchemaValidatorCreateFrame) {
                    allocator.copyFrom(this@validate.allocator)
                    configuration = arena.allocate(Core.SchemaValidatorConfiguration).apply {
                        this.schema = schema.schema
                        validationMode = validation.mode
                        this.governingType.copyFrom(governingType)
                        resultBuilder.copyFrom(arena.call(Core.ArenaTreeAsTreeBuilderFrame) { this.arenaTree = arenaTree }.returned)
                        reportSink.copyFrom(reportSink(this@calling, reports, false))
                        errorRecord = record.coreAddress
                    }.coreAddress
                    this.validator = validatorSlot.address
                }.returned)
                validator = validatorSlot.buffer.getLong(0)
            }
            fun validatorBuilder(): Core.TreeBuilder =
                arena.call(Core.SchemaValidatorAsTreeBuilderFrame) { this.validator = validator }.returned
            if (validation.node != null) {
                // A copy goes through the validator, so XSD assesses the
                // infoset, not earlier annotations (schema.h).
                val node = firstNode(this, validation.node)
                    ?: throw failure(CoreEnum.Status.INVALID_ARGUMENT, null)
                val kind = arena.allocate(Core.NodeDescription)
                if (arena.call(Core.NodeDescribeFrame) {
                        this.node.copyFrom(node)
                        description = kind.coreAddress
                    }.returned != CoreEnum.Status.OK ||
                    (kind.nodeKind != CoreEnum.NodeKind.DOCUMENT && kind.nodeKind != CoreEnum.NodeKind.ELEMENT)
                ) {
                    throw failure(CoreEnum.Status.INVALID_ARGUMENT, null)
                }
                var baseUriText = ByteArray(0)
                if (kind.nodeKind == CoreEnum.NodeKind.ELEMENT) {
                    // dm:base-uri of an element to validate, the base URI of its copy.
                    val made = arena.allocate(Core.Sequence)
                    check(arena.call(Core.NodeMakeBaseUriFrame) {
                        itemHeap = this@validate.itemHeap
                        request = arena.allocate(Core.NodeValueRequest).apply { this.node.copyFrom(node) }.coreAddress
                        this.baseUri = made.coreAddress
                    }.returned)
                    baseUri = made
                    baseUriText = stringText(this, made)
                }
                // A validated copy keeps its source locations (D318).
                val location = arena.allocate(Core.SourceLocation)
                val keepsLocations = arena.call(Core.NodeGetLocationFrame) {
                    this.node.copyFrom(node)
                    this.location = location.coreAddress
                }.returned == CoreEnum.Status.OK && location.lineNumber != 0
                start(keepsLocations, baseUriText)
                check(arena.call(Core.TreeBuilderCopyNodeFrame) {
                    builder.copyFrom(validatorBuilder())
                    request = arena.allocate(Core.CopyRequest).apply {
                        this.node.copyFrom(node)
                        preservesNamespaces = true
                        inheritsNamespaces = true
                    }.coreAddress
                }.returned)
            } else {
                // Parsed into the validator in one pass, as sxml validate
                // does: reports carry the text's locations. External
                // entities are not read (the null entity resolver).
                val parserSlot = arena.allocate(8)
                check(arena.call(Core.XmlParserCreateFrame) {
                    allocator.copyFrom(this@validate.allocator)
                    configuration = arena.allocate(Core.XmlParserConfiguration).apply {
                        allocator.copyFrom(this@validate.allocator)
                        namePool = this@validate.namePool
                        limits.maximumEntityExpansionByteCount = VALIDATION_EXPANSION_BYTE_COUNT
                    }.coreAddress
                    this.parser = parserSlot.address
                }.returned)
                parser = parserSlot.buffer.getLong(0)
                start(true, ByteArray(0))
                check(arena.call(Core.XmlParserParseFrame) {
                    this.parser = parser
                    request = arena.allocate(Core.XmlParseRequest).apply {
                        arena.put(input, validation.text ?: ByteArray(0))
                        arena.put(sourceName, validation.documentUri)
                        arena.put(documentUri, validation.documentUri)
                        arena.put(this.baseUri, validation.documentUri)
                        diagnostic = record.diagnostic.coreAddress
                    }.coreAddress
                    builder.copyFrom(validatorBuilder())
                }.returned)
            }
            val outcome = arena.allocate(Core.ValidationOutcome)
            check(arena.call(Core.SchemaValidatorGetOutcomeFrame) {
                this.validator = validator
                this.outcome = outcome.coreAddress
            }.returned)
            if (outcome.validity == CoreEnum.Validity.INVALID) return@calling outcome.validity to null
            val treeSlot = arena.allocate(8)
            check(arena.call(Core.ArenaTreeFinishFrame) {
                this.arenaTree = arenaTree
                this.tree = treeSlot.address
            }.returned)
            tree = treeSlot.buffer.getLong(0)
            val root = arena.call(Core.NodeItemMakeFrame) { node.tree = tree }.returned
            outcome.validity to valueOf(this, root)
        } finally {
            if (validator != 0L) arena.call(Core.SchemaValidatorDestroyFrame) { this.validator = validator }
            if (tree != 0L) arena.call(Core.TreeReleaseFrame) { this.tree = tree }
            else if (arenaTree != 0L) arena.call(Core.ArenaTreeDestroyFrame) { this.arenaTree = arenaTree }
            if (parser != 0L) arena.call(Core.XmlParserDestroyFrame) { this.parser = parser }
            baseUri?.let { releaseSequence(it) }
        }
    }

/** The node of the first item of [sequence]; null when it has none or it
 *  is not a node. */
internal fun CoreProcessor.firstNode(call: CoreCall, sequence: Core.Sequence): Core.NodeReference? {
    val item = call.arena.allocate(Core.Item)
    if (call.arena.call(Core.SequenceGetItemFrame) {
            this.sequence.copyFrom(sequence)
            this.item = item.coreAddress
        }.returned != CoreEnum.Status.OK
    ) {
        return null
    }
    val node = call.arena.allocate(Core.NodeReference)
    return if (call.arena.call(Core.ItemGetNodeFrame) {
            this.item.copyFrom(item)
            this.node = node.coreAddress
        }.returned == CoreEnum.Status.OK
    ) node else null
}

/** The text of the string (or xs:anyURI) that is the first item of
 *  [sequence]; empty when absent. */
internal fun stringText(call: CoreCall, sequence: Core.Sequence): ByteArray {
    val item = call.arena.allocate(Core.Item)
    val datum = call.arena.allocate(Core.AtomicDatum)
    if (call.arena.call(Core.SequenceGetItemFrame) {
            this.sequence.copyFrom(sequence)
            this.item = item.coreAddress
        }.returned != CoreEnum.Status.OK ||
        call.arena.call(Core.AtomicItemGetDatumFrame) {
            this.item.copyFrom(item)
            this.datum = datum.coreAddress
        }.returned != CoreEnum.Status.OK ||
        datum.datumKind != CoreEnum.DatumKind.STRING
    ) {
        return ByteArray(0)
    }
    return datum.datumDetails.string.utf8.toByteArray()
}
