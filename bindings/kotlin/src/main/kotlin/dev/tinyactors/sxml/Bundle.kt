package dev.tinyactors.sxml

import java.util.concurrent.atomic.AtomicLong

/** Top-level metadata read from `fast.xml` inside a `.fast` bundle. */
data class BundleInfo(
    val name: String,
    val baseUri: String,
    val entrypointUri: String,
    val entrypointLanguage: ProgramLanguage,
    val requiredOptionalFeaturesMask: Int,
    val formatVersion: Int,
    val entryCount: Int,
    val isCompressed: Boolean,
)

/** Metadata for one entry inside an SXML application bundle. */
data class BundleEntryInfo(
    val path: String,
    val uri: String,
    val mediaType: String,
    val phase: String,
    val kind: BundleEntryKind,
    val encoding: BundleEntryEncoding,
    val byteCount: Int,
    val isLoaded: Boolean,
)

/** One entry to package when writing an SXML application bundle. */
data class BundleWriteEntry(
    val path: String,
    val uri: String,
    val kind: BundleEntryKind,
    val encoding: BundleEntryEncoding = BundleEntryEncoding.RAW,
    val mediaType: String = "",
    val phase: String = "",
    val content: ByteArray,
) {
    constructor(
        path: String,
        uri: String,
        kind: BundleEntryKind,
        encoding: BundleEntryEncoding = BundleEntryEncoding.RAW,
        mediaType: String = "",
        phase: String = "",
        text: String,
    ) : this(path, uri, kind, encoding, mediaType, phase, text.encodeToByteArray())
}

/** Request to write a `.fast` SXML application bundle. */
data class BundleWriteRequest(
    val compression: BundleCompression = BundleCompression.GZIP,
    val name: String = "",
    val baseUri: String = "",
    val entrypointUri: String = "",
    val entrypointLanguage: ProgramLanguage = ProgramLanguage.NONE,
    val entries: List<BundleWriteEntry>,
)

/** An immutable multi-language SXML application bundle opened from `.fast`. */
class Bundle internal constructor(
    handle: Long,
    val info: BundleInfo,
    val entries: List<BundleEntryInfo>,
) : AutoCloseable {
    private val rawHandle = AtomicLong(handle)
    private val registration: NativeCleaner.Registration
    private val uriIndex: Map<String, Int>

    init {
        val h = rawHandle
        registration = NativeCleaner.register(this) {
            val address = h.getAndSet(0L)
            if (address != 0L) {
                Native.bundleDestroy(address)
            }
        }
        val map = LinkedHashMap<String, Int>(entries.size)
        for (index in entries.indices) {
            map[entries[index].uri] = index
        }
        uriIndex = map
    }

    internal fun address(): Long {
        val address = rawHandle.get()
        if (address == 0L) {
            throw IllegalStateException("sxml: bundle is closed")
        }
        return address
    }

    /** Looks up a logical URI and returns its zero-based entry index, or `null` when absent. */
    fun findUri(uri: String): Int? {
        address()
        return uriIndex[uri]
    }

    /** Returns a copy of the loaded payload bytes for an entry index. */
    fun readEntry(index: Int): ByteArray {
        val address = address()
        val request = BundleReadEntryRequest(address, index)
        Native.bundleReadEntry(request)
        if (request.status != Status.OK.ordinal) {
            throw SxmlException(
                status = Status.of(request.status),
                code = "",
                codeNamespaceUri = "",
                codeLocalName = "",
                description = "bundle entry payload is not loaded or out of range",
                sourceName = "",
                lineNumber = 0,
                columnNumber = 0,
            )
        }
        return request.bytes ?: ByteArray(0)
    }

    /** Returns a copy of the loaded payload bytes for a logical URI. */
    fun readEntry(uri: String): ByteArray {
        val index = findUri(uri)
            ?: throw SxmlException(
                status = Status.INDEX_OUT_OF_RANGE,
                code = "",
                codeNamespaceUri = "",
                codeLocalName = "",
                description = "bundle URI not found: $uri",
                sourceName = "",
                lineNumber = 0,
                columnNumber = 0,
            )
        return readEntry(index)
    }

    override fun close() {
        registration.clean()
    }
}

private fun openBundleInternal(
    archive: ByteArray,
    inspectOnly: Boolean,
    maximumUncompressedByteCount: Int,
): Bundle {
    val request = BundleOpenRequest(archive, inspectOnly, maximumUncompressedByteCount)
    Native.bundleOpen(request)
    if (request.status != Status.OK.ordinal || request.handle == 0L) {
        throw SxmlException(
            status = Status.of(request.status),
            code = "",
            codeNamespaceUri = "",
            codeLocalName = "",
            description = "invalid or unsupported sxml bundle archive",
            sourceName = "",
            lineNumber = 0,
            columnNumber = 0,
        )
    }
    val paths = request.entryPaths ?: emptyArray()
    val uris = request.entryUris ?: emptyArray()
    val mediaTypes = request.entryMediaTypes ?: emptyArray()
    val phases = request.entryPhases ?: emptyArray()
    val kinds = request.entryKinds ?: IntArray(0)
    val encodings = request.entryEncodings ?: IntArray(0)
    val byteCounts = request.entryByteCounts ?: IntArray(0)
    val loaded = request.entryLoaded ?: BooleanArray(0)
    val entries = ArrayList<BundleEntryInfo>(paths.size)
    for (index in paths.indices) {
        entries.add(
            BundleEntryInfo(
                path = paths[index].decodeToString(),
                uri = uris[index].decodeToString(),
                mediaType = mediaTypes[index].decodeToString(),
                phase = phases[index].decodeToString(),
                kind = BundleEntryKind.of(kinds[index]),
                encoding = BundleEntryEncoding.entries.getOrElse(encodings[index]) {
                    BundleEntryEncoding.RAW
                },
                byteCount = byteCounts[index],
                isLoaded = loaded[index],
            ),
        )
    }
    val info = BundleInfo(
        name = request.name?.decodeToString() ?: "",
        baseUri = request.baseUri?.decodeToString() ?: "",
        entrypointUri = request.entrypointUri?.decodeToString() ?: "",
        entrypointLanguage = ProgramLanguage.of(request.entrypointLanguage),
        requiredOptionalFeaturesMask = request.requiredOptionalFeaturesMask,
        formatVersion = request.formatVersion,
        entryCount = entries.size,
        isCompressed = request.isCompressed,
    )
    return Bundle(request.handle, info, entries)
}

/** Reads only `fast.xml` from a `.fast` bundle without loading payloads. */
fun Sxml.inspectBundle(archive: ByteArray): Bundle = openBundleInternal(archive, true, 0)

/** Opens a `.fast` SXML application bundle. */
fun Sxml.openBundle(archive: ByteArray, maximumUncompressedByteCount: Int = 0): Bundle =
    openBundleInternal(archive, false, maximumUncompressedByteCount)

/** Mounts `bundle` as this processor's primary resource resolver, or unmounts when `null`. */
fun Processor.mountBundle(bundle: Bundle?): Unit = synchronized(state) {
    state.enter()
    val request = BundleMountRequest(state.processor, bundle?.address() ?: 0L)
    Native.processorMountBundle(request)
    if (request.status != Status.OK.ordinal) {
        throw state.failure(request)
    }
}

private fun bundleException(status: Status, description: String): SxmlException =
    SxmlException(
        status = status,
        code = "",
        codeNamespaceUri = "",
        codeLocalName = "",
        description = description,
        sourceName = "",
        lineNumber = 0,
        columnNumber = 0,
    )

/**
 * Mounts [bundle], runs its entrypoint (or [entryUri]), and returns the resulting XDM [Value].
 * Supports XPath, XQuery, and XSLT entries; for Schematron validation, mount the bundle and
 * call [loadSchematron].
 */
fun Processor.runBundle(
    bundle: Bundle,
    entryUri: String? = null,
    context: Any? = null,
    variables: Map<String, Any?> = emptyMap(),
): Value {
    val targetUri = entryUri ?: bundle.info.entrypointUri
    if (targetUri.isEmpty()) {
        throw bundleException(
            Status.INVALID_ARGUMENT,
            "bundle has no entrypoint URI; pass entryUri",
        )
    }
    val index = bundle.findUri(targetUri)
        ?: throw bundleException(
            Status.INDEX_OUT_OF_RANGE,
            "bundle URI not found: $targetUri",
        )
    val entry = bundle.entries[index]
    val payload = bundle.readEntry(index)
    val language =
        if (entryUri == null && bundle.info.entrypointLanguage != ProgramLanguage.NONE) {
            bundle.info.entrypointLanguage
        } else {
            when (entry.kind) {
                BundleEntryKind.XPATH -> ProgramLanguage.XPATH
                BundleEntryKind.XQUERY -> ProgramLanguage.XQUERY
                BundleEntryKind.XSLT -> ProgramLanguage.XSLT
                BundleEntryKind.SCHEMATRON -> ProgramLanguage.SCHEMATRON
                else -> ProgramLanguage.NONE
            }
        }

    mountBundle(bundle)
    try {
        return when (language) {
            ProgramLanguage.XQUERY -> {
                val query =
                    if (entry.encoding == BundleEntryEncoding.SXMLC) {
                        loadQuery(payload)
                    } else {
                        compileQuery(payload.decodeToString(), baseUri = entry.uri)
                    }
                query.use { it.evaluate(context = context, variables = variables) }
            }
            ProgramLanguage.XPATH -> {
                val expression =
                    if (entry.encoding == BundleEntryEncoding.SXMLC) {
                        loadExpression(payload)
                    } else {
                        compile(payload.decodeToString(), baseUri = entry.uri)
                    }
                expression.use { it.evaluate(context = context, variables = variables) }
            }
            ProgramLanguage.XSLT -> {
                val stylesheet =
                    if (entry.encoding == BundleEntryEncoding.SXMLC) {
                        loadStylesheet(payload)
                    } else {
                        compileStylesheet(payload, baseUri = entry.uri)
                    }
                stylesheet.use { sheet ->
                    val transformed =
                        sheet.transform(
                            source = context,
                            parameters = variables,
                            delivery = ResultDelivery.RAW,
                        )
                    for (document in transformed.resultDocuments) {
                        document.value?.close()
                    }
                    transformed.value ?: value(emptyList<Any?>())
                }
            }
            ProgramLanguage.SCHEMATRON ->
                throw bundleException(
                    Status.INVALID_ARGUMENT,
                    "Schematron bundle entries return a validation report; use mountBundle + loadSchematron",
                )
            ProgramLanguage.NONE ->
                throw bundleException(
                    Status.INVALID_ARGUMENT,
                    "bundle entry '$targetUri' is not a runnable XPath, XQuery, or XSLT program",
                )
        }
    } finally {
        mountBundle(null)
    }
}

/** Opens raw `.fast` bytes and runs the bundle's entrypoint (or [entryUri]). */
fun Processor.runBundle(
    archive: ByteArray,
    entryUri: String? = null,
    context: Any? = null,
    variables: Map<String, Any?> = emptyMap(),
): Value =
    Sxml.openBundle(archive).use { bundle ->
        runBundle(bundle, entryUri = entryUri, context = context, variables = variables)
    }

/** Packages entries into a `.fast` SXML application bundle. */
fun Processor.writeBundle(request: BundleWriteRequest): ByteArray = synchronized(state) {
    state.enter()
    val n = request.entries.size
    val nativeRequest = BundleWriteRequestNative(
        processor = state.processor,
        compression = request.compression.ordinal,
        name = request.name.encodeToByteArray(),
        baseUri = request.baseUri.encodeToByteArray(),
        entrypointUri = request.entrypointUri.encodeToByteArray(),
        entrypointLanguage = request.entrypointLanguage.ordinal,
        entryPaths = Array(n) { request.entries[it].path.encodeToByteArray() },
        entryUris = Array(n) { request.entries[it].uri.encodeToByteArray() },
        entryMediaTypes = Array(n) { request.entries[it].mediaType.encodeToByteArray() },
        entryPhases = Array(n) { request.entries[it].phase.encodeToByteArray() },
        entryKinds = IntArray(n) { request.entries[it].kind.ordinal },
        entryEncodings = IntArray(n) { request.entries[it].encoding.ordinal },
        entryContents = Array(n) { request.entries[it].content },
    )
    Native.bundleWrite(nativeRequest)
    nativeRequest.output ?: throw state.failure(nativeRequest)
}
