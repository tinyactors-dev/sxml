package dev.tinyactors.sxml

import java.io.OutputStream

/** Header metadata read from a precompiled `.sxmlc` container without loading it. */
data class ProgramInfo(
    val language: ProgramLanguage,
    val codeFormat: ProgramCodeFormat,
    val formatVersion: Int,
    val requiredOptionalFeaturesMask: Int,
    val payloadByteCount: Int,
    val nativeTableFingerprint: Long,
    val featuresFingerprint: Long,
)

/** Options for disassembling a compiled program's linear register bytecode. */
data class DisassembleOptions(
    val format: ProgramDisassemblyFormat = ProgramDisassemblyFormat.TEXT,
    val omitSourceLocations: Boolean = false,
    val omitConstants: Boolean = false,
    val functionIndex: Int = 0,
)

data class ProgramDisassemblySource(
    val name: String,
    val line: Int,
    val column: Int,
)

data class ProgramDisassemblyConstant(
    val index: Int,
    val value: String,
)

data class ProgramDisassemblyGlobal(
    val index: Int,
    val namespaceUri: String,
    val localName: String,
    val external: Boolean,
    val stylesheetParameter: Boolean,
    val initializerFunction: Int,
)

data class ProgramDisassemblyModule(
    val index: Int,
    val sourceName: String,
    val staticBaseUri: String,
)

data class ProgramDisassemblyInstruction(
    val pc: Int,
    val opcode: Int,
    val mnemonic: String,
    val flags: Int,
    val destination: Int,
    val operand: Long,
    val branchTargetPc: Int,
    val operands: String,
    val text: String,
    val source: ProgramDisassemblySource?,
)

data class ProgramDisassemblyFunction(
    val index: Int,
    val isMain: Boolean,
    val namespaceUri: String,
    val localName: String,
    val parameterCount: Int,
    val slotCount: Int,
    val entryPc: Int,
    val firstPc: Int,
    val instructionCount: Int,
    val source: ProgramDisassemblySource?,
    val instructions: List<ProgramDisassemblyInstruction>,
)

/** Structured bytecode disassembly decoded from JSON disassembly output. */
data class ProgramDisassembly(
    val language: ProgramLanguage,
    val hasIr: Boolean,
    val functionCount: Int,
    val instructionCount: Int,
    val constantCount: Int,
    val globalCount: Int,
    val moduleCount: Int,
    val spanCount: Int,
    val constants: List<ProgramDisassemblyConstant>,
    val globals: List<ProgramDisassemblyGlobal>,
    val modules: List<ProgramDisassemblyModule>,
    val functions: List<ProgramDisassemblyFunction>,
)

/** Validates a `.sxmlc` container header and CRC-32 checksum without needing a [Processor]. */
fun Sxml.inspectProgram(image: ByteArray): ProgramInfo {
    val request = ProgramInspectRequest(image)
    Native.programInspect(request)
    if (request.status != Status.OK.ordinal) {
        throw SxmlException(
            status = Status.of(request.status),
            code = "",
            codeNamespaceUri = "",
            codeLocalName = "",
            description = "invalid or unsupported .sxmlc program container",
            sourceName = "",
            lineNumber = 0,
            columnNumber = 0,
        )
    }
    return ProgramInfo(
        language = ProgramLanguage.of(request.language),
        codeFormat = ProgramCodeFormat.of(request.codeFormat),
        formatVersion = request.formatVersion,
        requiredOptionalFeaturesMask = request.requiredOptionalFeaturesMask,
        payloadByteCount = request.payloadByteCount,
        nativeTableFingerprint = request.nativeTableFingerprint,
        featuresFingerprint = request.featuresFingerprint,
    )
}

/** Validates a `.sxmlc` container header and CRC-32 checksum and returns its metadata. */
fun Processor.inspectProgram(image: ByteArray): ProgramInfo = Sxml.inspectProgram(image)

/** Loads a precompiled XPath 4.0 expression from a `.sxmlc` container image. */
fun Processor.loadExpression(image: ByteArray): XPathExpression = synchronized(state) {
    state.enter()
    val request = ProgramLoadRequest(state.processor, HandleKind.EXPRESSION, image)
    Native.programLoad(request)
    if (request.handle == 0L) {
        throw state.failure(request)
    }
    val raw = request.variables ?: emptyArray()
    val variables = ArrayList<String>(raw.size / 2)
    var index = 0
    while (index + 1 < raw.size) {
        val uri = raw[index].decodeToString()
        val local = raw[index + 1].decodeToString()
        variables.add(if (uri.isEmpty()) local else "Q{$uri}$local")
        index += 2
    }
    XPathExpression(this, request.handle, variables)
}

/** Loads a precompiled XQuery 4.0 main module from a `.sxmlc` container image. */
fun Processor.loadQuery(image: ByteArray): XQuery = synchronized(state) {
    state.enter()
    val request = ProgramLoadRequest(state.processor, HandleKind.QUERY, image)
    Native.programLoad(request)
    if (request.handle == 0L) {
        throw state.failure(request)
    }
    XQuery(this, request.handle, request.isUpdating)
}

/** Loads a precompiled XSLT 4.0 stylesheet from a `.sxmlc` container image. */
fun Processor.loadStylesheet(image: ByteArray): Stylesheet = synchronized(state) {
    state.enter()
    val request = ProgramLoadRequest(state.processor, HandleKind.STYLESHEET, image)
    Native.programLoad(request)
    if (request.handle == 0L) {
        throw state.failure(request)
    }
    Stylesheet(this, request.handle)
}

/** Loads a precompiled ISO Schematron schema from a `.sxmlc` container image. */
fun Processor.loadSchematron(image: ByteArray): Schematron = synchronized(state) {
    state.enter()
    val request = ProgramLoadRequest(state.processor, HandleKind.SCHEMATRON, image)
    Native.programLoad(request)
    if (request.handle == 0L) {
        throw state.failure(request)
    }
    Schematron(
        processor = this,
        handle = request.handle,
        title = request.title?.decodeToString() ?: "",
        schemaVersion = request.schemaVersion?.decodeToString() ?: "",
        schematronEdition = request.schematronEdition?.decodeToString() ?: "",
        queryBinding = request.queryBinding?.decodeToString() ?: "",
        phase = request.effectivePhase?.decodeToString() ?: "",
    )
}

/** Serializes this compiled XPath expression into a portable `.sxmlc` container. */
fun XPathExpression.save(): ByteArray = saveProgram(processor, HandleKind.EXPRESSION) { address() }

/** Streams this compiled XPath expression's `.sxmlc` container bytes in chunks. */
fun XPathExpression.saveTo(chunkSize: Int = 0, onChunk: (ByteArray) -> Unit) =
    saveProgramTo(processor, HandleKind.EXPRESSION, chunkSize, onChunk) { address() }

/** Streams this compiled XPath expression's `.sxmlc` container bytes to an [OutputStream]. */
fun XPathExpression.saveTo(output: OutputStream, chunkSize: Int = 0) =
    saveTo(chunkSize) { output.write(it) }

/** Disassembles this expression's bytecode in text, JSON, or XML format. */
fun XPathExpression.disassemble(options: DisassembleOptions = DisassembleOptions()): String =
    disassembleProgram(processor, HandleKind.EXPRESSION, options) { address() }

/** Streams this expression's UTF-8 bytecode disassembly in chunks. */
fun XPathExpression.disassembleTo(
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
    onChunk: (ByteArray) -> Unit,
) = disassembleProgramTo(processor, HandleKind.EXPRESSION, options, chunkSize, onChunk) { address() }

/** Streams this expression's UTF-8 bytecode disassembly to an [OutputStream]. */
fun XPathExpression.disassembleTo(
    output: OutputStream,
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
) = disassembleTo(options, chunkSize) { output.write(it) }

/** Returns the structured bytecode disassembly of this expression. */
fun XPathExpression.inspectBytecode(
    omitSourceLocations: Boolean = false,
    omitConstants: Boolean = false,
    functionIndex: Int = 0,
): ProgramDisassembly = parseProgramDisassembly(
    disassemble(
        DisassembleOptions(
            format = ProgramDisassemblyFormat.JSON,
            omitSourceLocations = omitSourceLocations,
            omitConstants = omitConstants,
            functionIndex = functionIndex,
        ),
    ),
)

/** Serializes this compiled XQuery module into a portable `.sxmlc` container. */
fun XQuery.save(): ByteArray = saveProgram(processor, HandleKind.QUERY) { address() }

/** Streams this compiled XQuery module's `.sxmlc` container bytes in chunks. */
fun XQuery.saveTo(chunkSize: Int = 0, onChunk: (ByteArray) -> Unit) =
    saveProgramTo(processor, HandleKind.QUERY, chunkSize, onChunk) { address() }

/** Streams this compiled XQuery module's `.sxmlc` container bytes to an [OutputStream]. */
fun XQuery.saveTo(output: OutputStream, chunkSize: Int = 0) =
    saveTo(chunkSize) { output.write(it) }

/** Disassembles this query's bytecode in text, JSON, or XML format. */
fun XQuery.disassemble(options: DisassembleOptions = DisassembleOptions()): String =
    disassembleProgram(processor, HandleKind.QUERY, options) { address() }

/** Streams this query's UTF-8 bytecode disassembly in chunks. */
fun XQuery.disassembleTo(
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
    onChunk: (ByteArray) -> Unit,
) = disassembleProgramTo(processor, HandleKind.QUERY, options, chunkSize, onChunk) { address() }

/** Streams this query's UTF-8 bytecode disassembly to an [OutputStream]. */
fun XQuery.disassembleTo(
    output: OutputStream,
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
) = disassembleTo(options, chunkSize) { output.write(it) }

/** Returns the structured bytecode disassembly of this query. */
fun XQuery.inspectBytecode(
    omitSourceLocations: Boolean = false,
    omitConstants: Boolean = false,
    functionIndex: Int = 0,
): ProgramDisassembly = parseProgramDisassembly(
    disassemble(
        DisassembleOptions(
            format = ProgramDisassemblyFormat.JSON,
            omitSourceLocations = omitSourceLocations,
            omitConstants = omitConstants,
            functionIndex = functionIndex,
        ),
    ),
)

/** Serializes this compiled XSLT stylesheet into a portable `.sxmlc` container. */
fun Stylesheet.save(): ByteArray = saveProgram(processor, HandleKind.STYLESHEET) { address() }

/** Streams this compiled XSLT stylesheet's `.sxmlc` container bytes in chunks. */
fun Stylesheet.saveTo(chunkSize: Int = 0, onChunk: (ByteArray) -> Unit) =
    saveProgramTo(processor, HandleKind.STYLESHEET, chunkSize, onChunk) { address() }

/** Streams this compiled XSLT stylesheet's `.sxmlc` container bytes to an [OutputStream]. */
fun Stylesheet.saveTo(output: OutputStream, chunkSize: Int = 0) =
    saveTo(chunkSize) { output.write(it) }

/** Disassembles this stylesheet's bytecode in text, JSON, or XML format. */
fun Stylesheet.disassemble(options: DisassembleOptions = DisassembleOptions()): String =
    disassembleProgram(processor, HandleKind.STYLESHEET, options) { address() }

/** Streams this stylesheet's UTF-8 bytecode disassembly in chunks. */
fun Stylesheet.disassembleTo(
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
    onChunk: (ByteArray) -> Unit,
) = disassembleProgramTo(processor, HandleKind.STYLESHEET, options, chunkSize, onChunk) { address() }

/** Streams this stylesheet's UTF-8 bytecode disassembly to an [OutputStream]. */
fun Stylesheet.disassembleTo(
    output: OutputStream,
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
) = disassembleTo(options, chunkSize) { output.write(it) }

/** Returns the structured bytecode disassembly of this stylesheet. */
fun Stylesheet.inspectBytecode(
    omitSourceLocations: Boolean = false,
    omitConstants: Boolean = false,
    functionIndex: Int = 0,
): ProgramDisassembly = parseProgramDisassembly(
    disassemble(
        DisassembleOptions(
            format = ProgramDisassemblyFormat.JSON,
            omitSourceLocations = omitSourceLocations,
            omitConstants = omitConstants,
            functionIndex = functionIndex,
        ),
    ),
)

/** Serializes this compiled Schematron schema into a portable `.sxmlc` container. */
fun Schematron.save(): ByteArray = saveProgram(processor, HandleKind.SCHEMATRON) { address() }

/** Streams this compiled Schematron schema's `.sxmlc` container bytes in chunks. */
fun Schematron.saveTo(chunkSize: Int = 0, onChunk: (ByteArray) -> Unit) =
    saveProgramTo(processor, HandleKind.SCHEMATRON, chunkSize, onChunk) { address() }

/** Streams this compiled Schematron schema's `.sxmlc` container bytes to an [OutputStream]. */
fun Schematron.saveTo(output: OutputStream, chunkSize: Int = 0) =
    saveTo(chunkSize) { output.write(it) }

/** Disassembles this Schematron schema's bytecode in text, JSON, or XML format. */
fun Schematron.disassemble(options: DisassembleOptions = DisassembleOptions()): String =
    disassembleProgram(processor, HandleKind.SCHEMATRON, options) { address() }

/** Streams this Schematron schema's UTF-8 bytecode disassembly in chunks. */
fun Schematron.disassembleTo(
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
    onChunk: (ByteArray) -> Unit,
) = disassembleProgramTo(processor, HandleKind.SCHEMATRON, options, chunkSize, onChunk) { address() }

/** Streams this Schematron schema's UTF-8 bytecode disassembly to an [OutputStream]. */
fun Schematron.disassembleTo(
    output: OutputStream,
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
) = disassembleTo(options, chunkSize) { output.write(it) }

/** Returns the structured bytecode disassembly of this Schematron schema. */
fun Schematron.inspectBytecode(
    omitSourceLocations: Boolean = false,
    omitConstants: Boolean = false,
    functionIndex: Int = 0,
): ProgramDisassembly = parseProgramDisassembly(
    disassemble(
        DisassembleOptions(
            format = ProgramDisassemblyFormat.JSON,
            omitSourceLocations = omitSourceLocations,
            omitConstants = omitConstants,
            functionIndex = functionIndex,
        ),
    ),
)

private fun saveProgram(processor: Processor, kind: Int, addressOf: () -> Long): ByteArray =
    synchronized(processor.state) {
        processor.state.enter()
        val request = ProgramSaveRequest(processor.state.processor, kind, addressOf(), null, 0)
        Native.programSave(request)
        request.output ?: throw processor.state.failure(request)
    }

private fun saveProgramTo(
    processor: Processor,
    kind: Int,
    chunkSize: Int,
    onChunk: (ByteArray) -> Unit,
    addressOf: () -> Long,
) = synchronized(processor.state) {
    processor.state.enter()
    val request = ProgramSaveRequest(
        processor.state.processor,
        kind,
        addressOf(),
        ProgramChunkSink { chunk -> onChunk(chunk) },
        chunkSize,
    )
    Native.programSave(request)
    if (request.error.status != Status.OK.ordinal) {
        throw processor.state.failure(request)
    }
}

private fun disassembleProgram(
    processor: Processor,
    kind: Int,
    options: DisassembleOptions,
    addressOf: () -> Long,
): String = synchronized(processor.state) {
    processor.state.enter()
    val request = ProgramDisassembleRequest(
        processor = processor.state.processor,
        kind = kind,
        target = addressOf(),
        format = options.format.ordinal,
        omitSourceLocations = options.omitSourceLocations,
        omitConstants = options.omitConstants,
        functionIndex = options.functionIndex,
        sink = null,
        chunkSize = 0,
    )
    Native.programDisassemble(request)
    val output = request.output ?: throw processor.state.failure(request)
    output.decodeToString()
}

private fun disassembleProgramTo(
    processor: Processor,
    kind: Int,
    options: DisassembleOptions,
    chunkSize: Int,
    onChunk: (ByteArray) -> Unit,
    addressOf: () -> Long,
) = synchronized(processor.state) {
    processor.state.enter()
    val request = ProgramDisassembleRequest(
        processor = processor.state.processor,
        kind = kind,
        target = addressOf(),
        format = options.format.ordinal,
        omitSourceLocations = options.omitSourceLocations,
        omitConstants = options.omitConstants,
        functionIndex = options.functionIndex,
        sink = ProgramChunkSink { chunk -> onChunk(chunk) },
        chunkSize = chunkSize,
    )
    Native.programDisassemble(request)
    if (request.error.status != Status.OK.ordinal) {
        throw processor.state.failure(request)
    }
}

private fun parseProgramLanguageName(name: String): ProgramLanguage = when (name) {
    "xpath" -> ProgramLanguage.XPATH
    "xquery" -> ProgramLanguage.XQUERY
    "xslt" -> ProgramLanguage.XSLT
    "schematron" -> ProgramLanguage.SCHEMATRON
    else -> ProgramLanguage.NONE
}

private fun parseDisassemblySource(raw: Any?): ProgramDisassemblySource? {
    @Suppress("UNCHECKED_CAST")
    val obj = raw as? Map<String, Any?> ?: return null
    return ProgramDisassemblySource(
        name = obj["name"] as? String ?: "",
        line = (obj["line"] as? Number)?.toInt() ?: 0,
        column = (obj["column"] as? Number)?.toInt() ?: 0,
    )
}

private fun parseProgramDisassembly(jsonText: String): ProgramDisassembly {
    @Suppress("UNCHECKED_CAST")
    val obj = MinimalJson.parse(jsonText) as Map<String, Any?>
    @Suppress("UNCHECKED_CAST")
    val rawConstants = (obj["constants"] as? List<Map<String, Any?>>) ?: emptyList()
    @Suppress("UNCHECKED_CAST")
    val rawGlobals = (obj["globals"] as? List<Map<String, Any?>>) ?: emptyList()
    @Suppress("UNCHECKED_CAST")
    val rawModules = (obj["modules"] as? List<Map<String, Any?>>) ?: emptyList()
    @Suppress("UNCHECKED_CAST")
    val rawFunctions = (obj["functions"] as? List<Map<String, Any?>>) ?: emptyList()
    return ProgramDisassembly(
        language = parseProgramLanguageName(obj["language"] as? String ?: ""),
        hasIr = obj["has_ir"] as? Boolean ?: false,
        functionCount = (obj["function_count"] as? Number)?.toInt() ?: 0,
        instructionCount = (obj["instruction_count"] as? Number)?.toInt() ?: 0,
        constantCount = (obj["constant_count"] as? Number)?.toInt() ?: 0,
        globalCount = (obj["global_count"] as? Number)?.toInt() ?: 0,
        moduleCount = (obj["module_count"] as? Number)?.toInt() ?: 0,
        spanCount = (obj["span_count"] as? Number)?.toInt() ?: 0,
        constants = rawConstants.map { item ->
            ProgramDisassemblyConstant(
                index = (item["index"] as? Number)?.toInt() ?: 0,
                value = item["value"] as? String ?: "",
            )
        },
        globals = rawGlobals.map { item ->
            ProgramDisassemblyGlobal(
                index = (item["index"] as? Number)?.toInt() ?: 0,
                namespaceUri = item["namespace_uri"] as? String ?: "",
                localName = item["local_name"] as? String ?: "",
                external = item["external"] as? Boolean ?: false,
                stylesheetParameter = item["stylesheet_parameter"] as? Boolean ?: false,
                initializerFunction = (item["initializer_function"] as? Number)?.toInt() ?: 0,
            )
        },
        modules = rawModules.map { item ->
            ProgramDisassemblyModule(
                index = (item["index"] as? Number)?.toInt() ?: 0,
                sourceName = item["source_name"] as? String ?: "",
                staticBaseUri = item["static_base_uri"] as? String ?: "",
            )
        },
        functions = rawFunctions.map { fn ->
            @Suppress("UNCHECKED_CAST")
            val rawInstructions = (fn["instructions"] as? List<Map<String, Any?>>) ?: emptyList()
            ProgramDisassemblyFunction(
                index = (fn["index"] as? Number)?.toInt() ?: 0,
                isMain = fn["is_main"] as? Boolean ?: false,
                namespaceUri = fn["namespace_uri"] as? String ?: "",
                localName = fn["local_name"] as? String ?: "",
                parameterCount = (fn["parameter_count"] as? Number)?.toInt() ?: 0,
                slotCount = (fn["slot_count"] as? Number)?.toInt() ?: 0,
                entryPc = (fn["entry_pc"] as? Number)?.toInt() ?: 0,
                firstPc = (fn["first_pc"] as? Number)?.toInt() ?: 0,
                instructionCount = (fn["instruction_count"] as? Number)?.toInt() ?: 0,
                source = parseDisassemblySource(fn["source"]),
                instructions = rawInstructions.map { insn ->
                    ProgramDisassemblyInstruction(
                        pc = (insn["pc"] as? Number)?.toInt() ?: 0,
                        opcode = (insn["opcode"] as? Number)?.toInt() ?: 0,
                        mnemonic = insn["mnemonic"] as? String ?: "",
                        flags = (insn["flags"] as? Number)?.toInt() ?: 0,
                        destination = (insn["destination"] as? Number)?.toInt() ?: 0,
                        operand = (insn["operand"] as? Number)?.toLong() ?: 0L,
                        branchTargetPc = (insn["branch_target_pc"] as? Number)?.toInt() ?: 0,
                        operands = insn["operands"] as? String ?: "",
                        text = insn["text"] as? String ?: "",
                        source = parseDisassemblySource(insn["source"]),
                    )
                },
            )
        },
    )
}
