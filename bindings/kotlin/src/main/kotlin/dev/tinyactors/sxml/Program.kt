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
fun Sxml.inspectProgram(image: ByteArray): ProgramInfo = CoreArena().use { arena ->
    val header = arena.allocate(Core.ProgramHeaderInfo)
    val status = arena.call(Core.ProgramImageInspectFrame) {
        arena.put(imageBytes, image)
        headerInfo = header.coreAddress
    }.returned
    if (status != CoreEnum.Status.OK) {
        throw SxmlException(
            status = Status.of(status),
            code = "",
            codeNamespaceUri = "",
            codeLocalName = "",
            description = "invalid or unsupported .sxmlc program container",
            sourceName = "",
            lineNumber = 0,
            columnNumber = 0,
        )
    }
    ProgramInfo(
        language = ProgramLanguage.of(header.language),
        codeFormat = ProgramCodeFormat.of(header.codeFormat),
        formatVersion = header.formatVersion,
        requiredOptionalFeaturesMask = header.requiredOptionalFeaturesMask,
        payloadByteCount = header.payloadByteCount,
        nativeTableFingerprint = header.nativeTableFingerprint,
        featuresFingerprint = header.featuresFingerprint,
    )
}

/** Reads [Sxml.inspectProgram]. */
fun Processor.inspectProgram(image: ByteArray): ProgramInfo = Sxml.inspectProgram(image)

/** Loads a precompiled XPath expression (.sxmlc). */
fun Processor.loadExpression(image: ByteArray): XPathExpression = synchronized(state) {
    state.enter()
    val core = state.processor
    val (expression, variables) = core.calling {
        val slot = arena.allocate(8)
        check(arena.call(Core.XpathExpressionLoadFrame) {
            allocator.copyFrom(core.allocator)
            request = loadRequest(this@calling, image).coreAddress
            expression = slot.address
        }.returned)
        core.expressionOf(this, slot.buffer.getLong(0))
    }
    XPathExpression(this, expression, variables)
}

/** The expression [loaded], which a call made, and the names of its
 *  variables, NCName or Q{uri}local; destroyed when they cannot be read. */
internal fun CoreProcessor.expressionOf(call: CoreCall, loaded: Long): Pair<CoreExpression, List<String>> {
    val count = call.arena.call(Core.XpathExpressionVariableCountFrame) { expression = loaded }.returned
    val names = IntArray(count.toInt())
    val variables = runCatching {
        names.indices.map { index ->
            val declaration = call.arena.allocate(Core.VariableDeclaration)
            call.check(call.arena.call(Core.XpathExpressionGetVariableFrame) {
                expression = loaded
                variableIndex = index.toLong()
                this.declaration = declaration.coreAddress
            }.returned)
            names[index] = declaration.variableName.index
            val (namespaceUri, localName) = nameParts(call, names[index])
            if (namespaceUri.isEmpty()) localName else "Q{$namespaceUri}$localName"
        }
    }.getOrElse { failure ->
        call.arena.call(Core.XpathExpressionDestroyFrame) { expression = loaded }
        throw failure
    }
    return CoreExpression(this, loaded, names) to variables
}

/** Loads a precompiled XQuery main module (.sxmlc). */
fun Processor.loadQuery(image: ByteArray): XQuery = synchronized(state) {
    state.enter()
    val core = state.processor
    val loaded = core.calling {
        val slot = arena.allocate(8)
        check(arena.call(Core.XqueryQueryLoadFrame) {
            allocator.copyFrom(core.allocator)
            request = loadRequest(this@calling, image).coreAddress
            query = slot.address
        }.returned)
        slot.buffer.getLong(0)
    }
    XQuery(this, CoreQuery(core, loaded))
}

/** Loads a precompiled XSLT stylesheet (.sxmlc). */
fun Processor.loadStylesheet(image: ByteArray): Stylesheet = synchronized(state) {
    state.enter()
    val core = state.processor
    val loaded = core.calling {
        val slot = arena.allocate(8)
        check(arena.call(Core.XsltStylesheetLoadFrame) {
            allocator.copyFrom(core.allocator)
            request = loadRequest(this@calling, image).coreAddress
            stylesheet = slot.address
        }.returned)
        slot.buffer.getLong(0)
    }
    Stylesheet(this, CoreStylesheet(core, loaded))
}

/** Loads a precompiled Schematron schema (.sxmlc). */
fun Processor.loadSchematron(image: ByteArray): Schematron = synchronized(state) {
    state.enter()
    val core = state.processor
    val loaded = core.calling {
        val slot = arena.allocate(8)
        check(arena.call(Core.SchematronLoadFrame) {
            allocator.copyFrom(core.allocator)
            request = loadRequest(this@calling, image).coreAddress
            schematron = slot.address
        }.returned)
        slot.buffer.getLong(0)
    }
    Schematron(this, CoreSchematron(core, loaded))
}

/** The request that loads [image] into the processor of [call]. */
private fun loadRequest(call: CoreCall, image: ByteArray): Core.ProgramLoadRequest =
    call.arena.allocate(Core.ProgramLoadRequest).apply {
        processor = call.core.processor
        call.arena.put(imageBytes, image)
        diagnostic = call.record.diagnostic.coreAddress
    }

fun XPathExpression.save(): ByteArray = saveProgram(processor) { expression() }

/** Streams this compiled XPath expression's `.sxmlc` container bytes in chunks. */
fun XPathExpression.saveTo(chunkSize: Int = 0, onChunk: (ByteArray) -> Unit) =
    saveProgramTo(processor, chunkSize, onChunk) { expression() }

/** Streams this compiled XPath expression's `.sxmlc` container bytes to an [OutputStream]. */
fun XPathExpression.saveTo(output: OutputStream, chunkSize: Int = 0) =
    saveTo(chunkSize) { output.write(it) }

/** Disassembles this expression's bytecode in text, JSON, or XML format. */
fun XPathExpression.disassemble(options: DisassembleOptions = DisassembleOptions()): String =
    disassembleProgram(processor, options) { expression() }

/** Streams this expression's UTF-8 bytecode disassembly in chunks. */
fun XPathExpression.disassembleTo(
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
    onChunk: (ByteArray) -> Unit,
) = disassembleProgramTo(processor, options, chunkSize, onChunk) { expression() }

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
fun XQuery.save(): ByteArray = saveProgram(processor) { query() }

/** Streams this compiled XQuery module's `.sxmlc` container bytes in chunks. */
fun XQuery.saveTo(chunkSize: Int = 0, onChunk: (ByteArray) -> Unit) =
    saveProgramTo(processor, chunkSize, onChunk) { query() }

/** Streams this compiled XQuery module's `.sxmlc` container bytes to an [OutputStream]. */
fun XQuery.saveTo(output: OutputStream, chunkSize: Int = 0) =
    saveTo(chunkSize) { output.write(it) }

/** Disassembles this query's bytecode in text, JSON, or XML format. */
fun XQuery.disassemble(options: DisassembleOptions = DisassembleOptions()): String =
    disassembleProgram(processor, options) { query() }

/** Streams this query's UTF-8 bytecode disassembly in chunks. */
fun XQuery.disassembleTo(
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
    onChunk: (ByteArray) -> Unit,
) = disassembleProgramTo(processor, options, chunkSize, onChunk) { query() }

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
fun Stylesheet.save(): ByteArray = saveProgram(processor) { stylesheet() }

/** Streams this compiled XSLT stylesheet's `.sxmlc` container bytes in chunks. */
fun Stylesheet.saveTo(chunkSize: Int = 0, onChunk: (ByteArray) -> Unit) =
    saveProgramTo(processor, chunkSize, onChunk) { stylesheet() }

/** Streams this compiled XSLT stylesheet's `.sxmlc` container bytes to an [OutputStream]. */
fun Stylesheet.saveTo(output: OutputStream, chunkSize: Int = 0) =
    saveTo(chunkSize) { output.write(it) }

/** Disassembles this stylesheet's bytecode in text, JSON, or XML format. */
fun Stylesheet.disassemble(options: DisassembleOptions = DisassembleOptions()): String =
    disassembleProgram(processor, options) { stylesheet() }

/** Streams this stylesheet's UTF-8 bytecode disassembly in chunks. */
fun Stylesheet.disassembleTo(
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
    onChunk: (ByteArray) -> Unit,
) = disassembleProgramTo(processor, options, chunkSize, onChunk) { stylesheet() }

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
fun Schematron.save(): ByteArray = saveProgram(processor) { schematron() }

/** Streams this compiled Schematron schema's `.sxmlc` container bytes in chunks. */
fun Schematron.saveTo(chunkSize: Int = 0, onChunk: (ByteArray) -> Unit) =
    saveProgramTo(processor, chunkSize, onChunk) { schematron() }

/** Streams this compiled Schematron schema's `.sxmlc` container bytes to an [OutputStream]. */
fun Schematron.saveTo(output: OutputStream, chunkSize: Int = 0) =
    saveTo(chunkSize) { output.write(it) }

/** Disassembles this Schematron schema's bytecode in text, JSON, or XML format. */
fun Schematron.disassemble(options: DisassembleOptions = DisassembleOptions()): String =
    disassembleProgram(processor, options) { schematron() }

/** Streams this Schematron schema's UTF-8 bytecode disassembly in chunks. */
fun Schematron.disassembleTo(
    options: DisassembleOptions = DisassembleOptions(),
    chunkSize: Int = 0,
    onChunk: (ByteArray) -> Unit,
) = disassembleProgramTo(processor, options, chunkSize, onChunk) { schematron() }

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

/** The program view of a compiled expression, query, stylesheet or
 *  Schematron schema. */
private fun programView(arena: CoreArena, program: CoreOwned): Core.ProgramView = when (program) {
    is CoreExpression -> arena.call(Core.XpathExpressionProgramFrame) { expression = program.expression }.returned
    is CoreQuery -> arena.call(Core.XqueryQueryProgramFrame) { query = program.query }.returned
    is CoreStylesheet -> arena.call(Core.XsltStylesheetProgramFrame) { stylesheet = program.stylesheet }.returned
    is CoreSchematron -> arena.call(Core.SchematronProgramFrame) { schematron = program.schematron }.returned
    else -> throw IllegalArgumentException("sxml: not a program")
}

/** Saves [program] as .sxmlc into [stream]; returns the status. */
private fun saveInto(arena: CoreArena, program: CoreOwned, stream: Core.OutputStream): Int = when (program) {
    is CoreExpression -> arena.call(Core.XpathExpressionSaveFrame) {
        expression = program.expression
        outputStream.copyFrom(stream)
    }.returned
    is CoreQuery -> arena.call(Core.XqueryQuerySaveFrame) {
        query = program.query
        outputStream.copyFrom(stream)
    }.returned
    is CoreStylesheet -> arena.call(Core.XsltStylesheetSaveFrame) {
        stylesheet = program.stylesheet
        outputStream.copyFrom(stream)
    }.returned
    is CoreSchematron -> arena.call(Core.SchematronSaveFrame) {
        schematron = program.schematron
        outputStream.copyFrom(stream)
    }.returned
    else -> throw IllegalArgumentException("sxml: not a program")
}

/** The chunks of [chunkSize] bytes (65,536 for 0) [onChunk] receives. */
private fun programChunks(chunkSize: Int, onChunk: (ByteArray) -> Unit): ChunkedOutput =
    ChunkedOutput(OutputRouter(OutputSink { chunk -> onChunk(chunk) }), if (chunkSize > 0) chunkSize else 65536)

/** Writes what [write] writes into [output], or returns it without. */
private fun programOutput(
    processor: Processor,
    output: ChunkedOutput?,
    write: CoreCall.(Core.OutputStream) -> Int,
): ByteArray = synchronized(processor.state) {
    processor.state.enter()
    val core = processor.state.processor
    core.calling { core.writing(this, output) { stream -> write(stream) } }
}

private fun saveProgram(processor: Processor, programOf: () -> CoreOwned): ByteArray =
    programOutput(processor, null) { stream -> saveInto(arena, programOf(), stream) }

private fun saveProgramTo(processor: Processor, chunkSize: Int, onChunk: (ByteArray) -> Unit, programOf: () -> CoreOwned) {
    programOutput(processor, programChunks(chunkSize, onChunk)) { stream -> saveInto(arena, programOf(), stream) }
}

/** Disassembles [program] into [stream] with [options]; returns the status. */
private fun disassembleInto(call: CoreCall, program: CoreOwned, options: DisassembleOptions, stream: Core.OutputStream): Int =
    call.arena.call(Core.ProgramDisassembleFrame) {
        view.copyFrom(programView(call.arena, program))
        this.options = call.arena.allocate(Core.ProgramDisassemblyOptions).apply {
            format = options.format.ordinal
            omitSourceLocations = options.omitSourceLocations
            omitConstants = options.omitConstants
            functionIndex = options.functionIndex
        }.coreAddress
        outputStream.copyFrom(stream)
    }.returned

private fun disassembleProgram(processor: Processor, options: DisassembleOptions, programOf: () -> CoreOwned): String =
    programOutput(processor, null) { stream -> disassembleInto(this, programOf(), options, stream) }.decodeToString()

private fun disassembleProgramTo(
    processor: Processor,
    options: DisassembleOptions,
    chunkSize: Int,
    onChunk: (ByteArray) -> Unit,
    programOf: () -> CoreOwned,
) {
    programOutput(processor, programChunks(chunkSize, onChunk)) { stream -> disassembleInto(this, programOf(), options, stream) }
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
