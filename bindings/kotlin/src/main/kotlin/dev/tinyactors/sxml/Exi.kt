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

internal object ExiFlags {
    const val PRESERVE_COMMENTS = 1 shl 0
    const val PRESERVE_PI = 1 shl 1
    const val PRESERVE_DTD = 1 shl 2
    const val PRESERVE_PREFIXES = 1 shl 3
    const val PRESERVE_LEXICAL_VALUES = 1 shl 4
    const val IS_FRAGMENT = 1 shl 5
    const val IS_STRICT = 1 shl 6
    const val ALLOWS_SELF_CONTAINED = 1 shl 7
    const val HAS_BLOCK_SIZE = 1 shl 8
    const val HAS_VALUE_MAX_LENGTH = 1 shl 9
    const val HAS_VALUE_PARTITION_CAPACITY = 1 shl 10
    const val INCLUDES_COOKIE = 1 shl 11
    const val INCLUDES_OPTIONS = 1 shl 12
    const val IS_CANONICAL = 1 shl 13
    const val INCLUDES_SCHEMA_ID = 1 shl 14
    const val OMITS_OPTIONS_DOCUMENT = 1 shl 15
    const val USES_UTC_TIME = 1 shl 16

    fun of(options: ExiOptions, encode: ExiEncodeOptions? = null): Int {
        var mask = 0
        if (options.preserve.comments) mask = mask or PRESERVE_COMMENTS
        if (options.preserve.processingInstructions) mask = mask or PRESERVE_PI
        if (options.preserve.dtd) mask = mask or PRESERVE_DTD
        if (options.preserve.prefixes) mask = mask or PRESERVE_PREFIXES
        if (options.preserve.lexicalValues) mask = mask or PRESERVE_LEXICAL_VALUES
        if (options.fragment) mask = mask or IS_FRAGMENT
        if (options.strict) mask = mask or IS_STRICT
        if (options.selfContained) mask = mask or ALLOWS_SELF_CONTAINED
        if (options.blockSize != null) mask = mask or HAS_BLOCK_SIZE
        if (options.valueMaxLength != null) mask = mask or HAS_VALUE_MAX_LENGTH
        if (options.valuePartitionCapacity != null) mask = mask or HAS_VALUE_PARTITION_CAPACITY
        if (encode != null) {
            if (encode.cookie) mask = mask or INCLUDES_COOKIE
            if (encode.includeOptions) mask = mask or INCLUDES_OPTIONS
            if (encode.canonical) mask = mask or IS_CANONICAL
            if (encode.includeSchemaId) mask = mask or INCLUDES_SCHEMA_ID
            if (encode.omitOptionsDocument) mask = mask or OMITS_OPTIONS_DOCUMENT
            if (encode.utcTime) mask = mask or USES_UTC_TIME
        }
        return mask
    }
}

internal fun encodeExiWith(processor: Processor, node: Value, encode: ExiEncodeOptions): ByteArray =
    synchronized(processor.state) {
        val state = processor.state
        state.enter()
        processor.checkOwn(node)
        val options = encode.options
        val schema = options.schema
        if (schema != null) {
            require(schema.processor === processor) { "sxml: schema belongs to a different processor" }
        }
        val names = Array(encode.selfContainedNames.size) { index ->
            encode.selfContainedNames[index].encodeToByteArray()
        }
        val request = ExiRequest(
            processor = state.processor,
            node = node.address(),
            data = null,
            uri = ByteArray(0),
            alignment = options.alignment.ordinal,
            flags = ExiFlags.of(options, encode),
            blockSize = options.blockSize ?: 0,
            valueMaxLength = options.valueMaxLength ?: 0,
            valuePartitionCapacity = options.valuePartitionCapacity ?: 0,
            schema = schema?.address() ?: 0L,
            selfContainedNames = names,
        )
        Native.exiEncode(request)
        request.output ?: throw state.failure(request)
    }

internal fun parseExiWith(
    processor: Processor,
    data: ByteArray,
    uri: String?,
    options: ExiOptions,
): Value = synchronized(processor.state) {
    val state = processor.state
    state.enter()
    val schema = options.schema
    if (schema != null) {
        require(schema.processor === processor) { "sxml: schema belongs to a different processor" }
    }
    val request = ExiRequest(
        processor = state.processor,
        node = 0L,
        data = data,
        uri = (uri ?: "").encodeToByteArray(),
        alignment = options.alignment.ordinal,
        flags = ExiFlags.of(options),
        blockSize = options.blockSize ?: 0,
        valueMaxLength = options.valueMaxLength ?: 0,
        valuePartitionCapacity = options.valuePartitionCapacity ?: 0,
        schema = schema?.address() ?: 0L,
        selfContainedNames = emptyArray(),
    )
    Native.exiParse(request)
    if (request.handle == 0L) {
        throw state.failure(request)
    }
    Value(processor, request.handle)
}
