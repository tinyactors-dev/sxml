package dev.tinyactors.sxml

/** A resolved diagnostic reference on a [SchematronFinding]. */
data class SchematronDiagnostic(
    val id: String,
    val text: String,
    val language: String?,
    val role: String?,
)

/** A resolved property reference on a [SchematronFinding]. */
data class SchematronProperty(
    val id: String,
    val text: String,
    val role: String?,
    val scheme: String?,
)

/** One finding from an ISO Schematron validation (`failed-assert`,
 *  `successful-report`, or `fired-rule`). */
data class SchematronFinding(
    val kind: String,
    val patternId: String?,
    val ruleId: String?,
    val id: String?,
    val role: String?,
    val flag: String?,
    val context: String?,
    val test: String?,
    val location: String?,
    val text: String?,
    val diagnostics: List<SchematronDiagnostic>,
    val properties: List<SchematronProperty>,
)

/** The result of validating a document against a compiled [Schematron] schema. */
data class SchematronResult(
    val valid: Boolean,
    val phase: String,
    val findings: List<SchematronFinding>,
    val svrl: String?,
)

/**
 * A compiled ISO Schematron schema (include/sxml/schematron.h), validating
 * many documents. [Processor.compileSchematron] makes it.
 */
class Schematron internal constructor(
    val processor: Processor,
    handle: Long,
    val title: String,
    val schemaVersion: String,
    val schematronEdition: String,
    val queryBinding: String,
    val phase: String,
    /** The schema's warnings (code "schematron:compatibility"): a
     *  parameter named twice in one pattern instance, a pattern's let read
     *  by another pattern, a rule's let after its assertions. Read as their
     *  authors mean them; each names the clause it deviates from. */
    val warnings: List<SchemaReport> = emptyList(),
) : AutoCloseable {
    private val native = NativeHandle(this, processor, HandleKind.SCHEMATRON, handle, "schematron")

    /** Validates a document or element node of this processor. */
    fun validate(
        node: Value,
        firedRules: Boolean = false,
        svrl: Boolean = false,
    ): SchematronResult = validateInput(node, null, null, firedRules, svrl)

    /** Validates XML text, parsed and validated in one pass. */
    fun validate(
        text: String,
        uri: String? = null,
        firedRules: Boolean = false,
        svrl: Boolean = false,
    ): SchematronResult = validateInput(null, text.encodeToByteArray(), uri, firedRules, svrl)

    /** Validates XML bytes in the encoding they declare. */
    fun validate(
        bytes: ByteArray,
        uri: String? = null,
        firedRules: Boolean = false,
        svrl: Boolean = false,
    ): SchematronResult = validateInput(null, bytes, uri, firedRules, svrl)

    /** Releases the compiled Schematron schema. Idempotent. */
    override fun close() = native.close()

    internal fun address(): Long = native.address()

    private fun validateInput(
        node: Value?,
        text: ByteArray?,
        uri: String?,
        firedRules: Boolean,
        svrl: Boolean,
    ): SchematronResult = synchronized(processor.state) {
        val state = processor.state
        state.enter()
        val address = native.address()
        if (node != null) {
            processor.checkOwn(node)
        }
        var flags = 0
        if (firedRules) flags = flags or FLAG_FIRED_RULES
        if (svrl) flags = flags or FLAG_SVRL
        val request = SchematronValidateRequest(
            processor = state.processor,
            schematron = address,
            node = node?.address() ?: 0L,
            text = text,
            documentUri = (uri ?: "").encodeToByteArray(),
            flags = flags,
        )
        Native.schematronValidate(request)
        val output = request.output ?: throw state.failure(request)
        parseSchematronResult(output.decodeToString())
    }

    private companion object {
        const val FLAG_FIRED_RULES = 1 shl 0
        const val FLAG_SVRL = 1 shl 1
    }
}

internal fun compileSchematronWith(
    processor: Processor,
    text: ByteArray?,
    uri: String?,
    baseUri: String?,
    phase: String?,
    parameters: Map<String, String>,
): Schematron = synchronized(processor.state) {
    val state = processor.state
    state.enter()
    val request = SchematronCompileRequest(
        processor = state.processor,
        text = text,
        uri = (uri ?: "").encodeToByteArray(),
        baseUri = (baseUri ?: "").encodeToByteArray(),
        phase = (phase ?: "").encodeToByteArray(),
        parameters = parameterTexts(parameters),
    )
    Native.schematronCompile(request)
    val allReports = schemaReports(processor.adoptSideResults(request.sideResults))
    // A compatibility report is a warning, kept with the schema.
    val (warnings, reports) = allReports.partition { it.code == "schematron:compatibility" }
    if (request.handle == 0L) {
        val failure = state.failure(request)
        if (reports.isNotEmpty() && failure is SxmlException) {
            throw SchemaException(failure, reports)
        }
        throw failure
    }
    Schematron(
        processor = processor,
        handle = request.handle,
        title = request.title?.decodeToString() ?: "",
        schemaVersion = request.schemaVersion?.decodeToString() ?: "",
        schematronEdition = request.schematronEdition?.decodeToString() ?: "",
        queryBinding = request.queryBinding?.decodeToString() ?: "",
        phase = request.effectivePhase?.decodeToString() ?: "",
        warnings = warnings,
    )
}

private fun parameterTexts(parameters: Map<String, String>): Array<ByteArray> {
    val result = ArrayList<ByteArray>(parameters.size * 2)
    for ((name, value) in parameters) {
        result.add(name.encodeToByteArray())
        result.add(value.encodeToByteArray())
    }
    return result.toTypedArray()
}

private fun parseSchematronResult(jsonText: String): SchematronResult {
    @Suppress("UNCHECKED_CAST")
    val obj = MinimalJson.parse(jsonText) as Map<String, Any?>
    @Suppress("UNCHECKED_CAST")
    val rawFindings = (obj["findings"] as? List<Map<String, Any?>>) ?: emptyList()
    val findings = rawFindings.map { item ->
        @Suppress("UNCHECKED_CAST")
        val rawDiagnostics = (item["diagnostics"] as? List<Map<String, Any?>>) ?: emptyList()
        @Suppress("UNCHECKED_CAST")
        val rawProperties = (item["properties"] as? List<Map<String, Any?>>) ?: emptyList()
        SchematronFinding(
            kind = item["kind"] as? String ?: "",
            patternId = item["patternId"] as? String,
            ruleId = item["ruleId"] as? String,
            id = item["id"] as? String,
            role = item["role"] as? String,
            flag = item["flag"] as? String,
            context = item["context"] as? String,
            test = item["test"] as? String,
            location = item["location"] as? String,
            text = item["text"] as? String,
            diagnostics = rawDiagnostics.map { diag ->
                SchematronDiagnostic(
                    id = diag["id"] as? String ?: "",
                    text = diag["text"] as? String ?: "",
                    language = diag["language"] as? String,
                    role = diag["role"] as? String,
                )
            },
            properties = rawProperties.map { prop ->
                SchematronProperty(
                    id = prop["id"] as? String ?: "",
                    text = prop["text"] as? String ?: "",
                    role = prop["role"] as? String,
                    scheme = prop["scheme"] as? String,
                )
            },
        )
    }
    return SchematronResult(
        valid = obj["valid"] as? Boolean ?: false,
        phase = obj["phase"] as? String ?: "",
        findings = findings,
        svrl = obj["svrl"] as? String,
    )
}

/** Minimal zero-dependency RFC 8259 JSON parser for host JSON outputs and tests. */
internal object MinimalJson {
    fun parse(text: String): Any? {
        val reader = Reader(text)
        val value = reader.readValue()
        reader.skipWhitespace()
        require(reader.index == text.length) { "trailing JSON characters at ${reader.index}" }
        return value
    }

    private class Reader(private val text: String) {
        var index = 0

        fun skipWhitespace() {
            while (index < text.length && text[index] in " \t\r\n") {
                index += 1
            }
        }

        fun readValue(): Any? {
            skipWhitespace()
            require(index < text.length) { "unexpected end of JSON" }
            return when (text[index]) {
                '{' -> readObject()
                '[' -> readArray()
                '"' -> readString()
                't' -> readLiteral("true", true)
                'f' -> readLiteral("false", false)
                'n' -> readLiteral("null", null)
                else -> readNumber()
            }
        }

        private fun readObject(): Map<String, Any?> {
            index += 1 // '{'
            val map = LinkedHashMap<String, Any?>()
            skipWhitespace()
            if (index < text.length && text[index] == '}') {
                index += 1
                return map
            }
            while (true) {
                skipWhitespace()
                val key = readString()
                skipWhitespace()
                require(index < text.length && text[index] == ':') { "expected ':' at $index" }
                index += 1
                map[key] = readValue()
                skipWhitespace()
                require(index < text.length) { "unterminated object" }
                when (text[index]) {
                    ',' -> index += 1
                    '}' -> {
                        index += 1
                        return map
                    }
                    else -> throw IllegalArgumentException("expected ',' or '}' at $index")
                }
            }
        }

        private fun readArray(): List<Any?> {
            index += 1 // '['
            val list = ArrayList<Any?>()
            skipWhitespace()
            if (index < text.length && text[index] == ']') {
                index += 1
                return list
            }
            while (true) {
                list.add(readValue())
                skipWhitespace()
                require(index < text.length) { "unterminated array" }
                when (text[index]) {
                    ',' -> index += 1
                    ']' -> {
                        index += 1
                        return list
                    }
                    else -> throw IllegalArgumentException("expected ',' or ']' at $index")
                }
            }
        }

        private fun readString(): String {
            require(text[index] == '"') { "expected '\"' at $index" }
            index += 1
            val out = StringBuilder()
            while (index < text.length) {
                val ch = text[index]
                index += 1
                when (ch) {
                    '"' -> return out.toString()
                    '\\' -> {
                        require(index < text.length) { "unterminated escape" }
                        val esc = text[index]
                        index += 1
                        when (esc) {
                            '"', '\\', '/' -> out.append(esc)
                            'b' -> out.append('\b')
                            'f' -> out.append('\u000C')
                            'n' -> out.append('\n')
                            'r' -> out.append('\r')
                            't' -> out.append('\t')
                            'u' -> {
                                require(index + 4 <= text.length) { "short \\u escape" }
                                out.append(text.substring(index, index + 4).toInt(16).toChar())
                                index += 4
                            }
                            else -> throw IllegalArgumentException("invalid escape \\$esc")
                        }
                    }
                    else -> out.append(ch)
                }
            }
            throw IllegalArgumentException("unterminated string")
        }

        private fun readLiteral(literal: String, value: Any?): Any? {
            require(text.startsWith(literal, index)) { "expected $literal at $index" }
            index += literal.length
            return value
        }

        private fun readNumber(): Number {
            val start = index
            if (index < text.length && text[index] == '-') index += 1
            while (index < text.length && text[index] in '0'..'9') index += 1
            var isFloat = false
            if (index < text.length && text[index] == '.') {
                isFloat = true
                index += 1
                while (index < text.length && text[index] in '0'..'9') index += 1
            }
            if (index < text.length && (text[index] == 'e' || text[index] == 'E')) {
                isFloat = true
                index += 1
                if (index < text.length && (text[index] == '+' || text[index] == '-')) index += 1
                while (index < text.length && text[index] in '0'..'9') index += 1
            }
            val raw = text.substring(start, index)
            return if (isFloat) raw.toDouble() else raw.toLong()
        }
    }
}
