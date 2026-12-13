package dev.tinyactors.sxml

import java.util.concurrent.atomic.AtomicReference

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

/** An opened sxml_bundle (include/sxml/bundle.h) and the archive bytes
 *  an uncompressed .tar's entries view, which live as long as it. */
internal class CoreBundle(val bundle: Long, private val archive: CoreBlock?) : CoreOwned {
    override fun release() {
        CoreArena().call(Core.BundleDestroyFrame) { bundle = this@CoreBundle.bundle }
    }
}

/** An immutable multi-language SXML application bundle opened from `.fast`. */
class Bundle internal constructor(
    bundle: CoreBundle,
    val info: BundleInfo,
    val entries: List<BundleEntryInfo>,
) : AutoCloseable {
    private val native = AtomicReference<CoreBundle?>(bundle)
    private val registration: NativeCleaner.Registration

    init {
        // The action refers to the native bundle, never to this object.
        val held = native
        registration = NativeCleaner.register(this) { held.getAndSet(null)?.release() }
    }

    /** The sxml_bundle, checked open. */
    internal fun handle(): Long = (native.get() ?: throw IllegalStateException("sxml: bundle is closed")).bundle

    /** Looks up a logical URI and returns its zero-based entry index, or `null` when absent. */
    fun findUri(uri: String): Int? {
        val arena = CoreArena()
        val index = arena.allocate(8)
        val status = arena.call(Core.BundleFindUriFrame) {
            bundle = handle()
            arena.put(this.uri, uri)
            entryIndex = index.address
        }.returned
        return if (status == CoreEnum.Status.OK) index.buffer.getLong(0).toInt() else null
    }

    /** Returns a copy of the loaded payload bytes for an entry index. */
    fun readEntry(index: Int): ByteArray {
        val arena = CoreArena()
        val bytes = arena.allocate(Core.ByteView)
        val status = if (index < 0) {
            CoreEnum.Status.INDEX_OUT_OF_RANGE
        } else {
            arena.call(Core.BundleReadEntryFrame) {
                bundle = handle()
                entryIndex = index.toLong()
                this.bytes = bytes.coreAddress
            }.returned
        }
        if (status != CoreEnum.Status.OK) {
            throw bundleFailure(status, "bundle entry payload is not loaded or out of range")
        }
        return bytes.toByteArray()
    }

    /** Returns a copy of the loaded payload bytes for a logical URI. */
    fun readEntry(uri: String): ByteArray {
        val index = findUri(uri)
            ?: throw bundleFailure(CoreEnum.Status.INDEX_OUT_OF_RANGE, "bundle URI not found: $uri")
        return readEntry(index)
    }

    override fun close() {
        registration.clean()
    }
}

/** A failure of a bundle operation, which has no error record. */
private fun bundleFailure(status: Int, description: String): SxmlException =
    SxmlException(Status.of(status), "", "", "", description, "", 0, 0)

private fun openBundleInternal(
    archive: ByteArray,
    inspectOnly: Boolean,
    maximumUncompressedByteCount: Int,
): Bundle {
    val arena = CoreArena()
    val isGzip = archive.size >= 2 && archive[0] == 0x1F.toByte() && archive[1] == 0x8B.toByte()
    // The entries of an uncompressed .tar opened from bytes view them.
    val kept = if (!inspectOnly && !isGzip) {
        CoreBlock.allocate(archive.size.toLong()).also { it.buffer.duplicate().put(archive) }
    } else {
        null
    }
    val request = arena.allocate(Core.BundleOpenRequest).apply {
        allocator.copyFrom(arena.call(Core.DefaultAllocatorFrame).returned)
        if (kept != null) {
            bytes.bytes = kept.address
            bytes.byteCount = archive.size.toLong()
        } else {
            arena.put(bytes, archive)
        }
        this.maximumUncompressedByteCount = maximumUncompressedByteCount.toLong()
    }
    val slot = arena.allocate(8)
    val status = if (inspectOnly) {
        arena.call(Core.BundleInspectFrame) { this.request = request.coreAddress; bundle = slot.address }.returned
    } else {
        arena.call(Core.BundleOpenFrame) { this.request = request.coreAddress; bundle = slot.address }.returned
    }
    if (status != CoreEnum.Status.OK || slot.buffer.getLong(0) == 0L) {
        throw bundleFailure(status, "invalid or unsupported sxml bundle archive")
    }
    val opened = CoreBundle(slot.buffer.getLong(0), kept)
    try {
        val info = arena.allocate(Core.BundleInfo)
        check(arena.call(Core.BundleGetInfoFrame) { bundle = opened.bundle; this.info = info.coreAddress }.returned == CoreEnum.Status.OK)
        fun text(view: Core.ByteView) = view.toByteArray().decodeToString()
        val entries = List(info.entryCount.toInt()) { index ->
            val entry = arena.allocate(Core.BundleEntryInfo)
            check(arena.call(Core.BundleGetEntryFrame) {
                bundle = opened.bundle
                entryIndex = index.toLong()
                this.entry = entry.coreAddress
            }.returned == CoreEnum.Status.OK)
            BundleEntryInfo(
                path = text(entry.path),
                uri = text(entry.uri),
                mediaType = text(entry.mediaType),
                phase = text(entry.phase),
                kind = BundleEntryKind.of(entry.kind),
                encoding = BundleEntryEncoding.entries.getOrElse(entry.encoding) { BundleEntryEncoding.RAW },
                byteCount = entry.byteCount.toInt(),
                isLoaded = entry.isLoaded != 0,
            )
        }
        val bundleInfo = BundleInfo(
            name = text(info.name),
            baseUri = text(info.baseUri),
            entrypointUri = text(info.entrypointUri),
            entrypointLanguage = ProgramLanguage.of(info.entrypointLanguage),
            requiredOptionalFeaturesMask = info.requiredOptionalFeaturesMask,
            formatVersion = info.formatVersion,
            entryCount = entries.size,
            isCompressed = info.isCompressed != 0,
        )
        return Bundle(opened, bundleInfo, entries)
    } catch (failure: Throwable) {
        opened.release()
        throw failure
    }
}

/** Reads only `fast.xml` from a `.fast` bundle without loading payloads. */
fun Sxml.inspectBundle(archive: ByteArray): Bundle = openBundleInternal(archive, true, 0)

/** Opens a `.fast` SXML application bundle. */
fun Sxml.openBundle(archive: ByteArray, maximumUncompressedByteCount: Int = 0): Bundle =
    openBundleInternal(archive, false, maximumUncompressedByteCount)

/**
 * Mounts `bundle` as this processor's primary resource resolver, or
 * unmounts when `null`: resources are asked of the bundle first, then of
 * the processor's resolver. Keep the bundle open while it is mounted.
 */
fun Processor.mountBundle(bundle: Bundle?): Unit = synchronized(state) {
    state.enter()
    state.processor.mount(bundle?.handle() ?: 0L)
    state.mountedBundle = bundle
}

/**
 * Temporarily mounts [bundle], runs its entrypoint (or [entryUri]), restores any previously
 * mounted bundle, and returns the resulting XDM [Value]. Supports XPath, XQuery, and XSLT
 * entries; for Schematron validation, mount the bundle and call [loadSchematron].
 */
fun Processor.runBundle(
    bundle: Bundle,
    entryUri: String? = null,
    context: Any? = null,
    variables: Map<String, Any?> = emptyMap(),
): Value = synchronized(state) {
    state.enter()
    val core = state.processor
    val opened = bundle.handle()
    val named = entryUri.orEmpty()
    val target = named.ifEmpty { bundle.info.entrypointUri }
    if (target.isEmpty()) {
        throw bundleFailure(CoreEnum.Status.INVALID_ARGUMENT, "bundle has no entrypoint URI; pass entry_uri")
    }
    val index = bundle.findUri(target)
        ?: throw bundleFailure(CoreEnum.Status.INDEX_OUT_OF_RANGE, "bundle entry URI not found")
    val entry = bundle.entries[index]
    if (!entry.isLoaded) {
        throw bundleFailure(CoreEnum.Status.INVALID_ARGUMENT, "bundle entry payload is not loaded")
    }
    val previous = core.mountedBundle
    val made = ArrayList<Value>()
    val sideResults = ArrayList<SideResult>()
    // Its imports, includes and documents come from the bundle first.
    core.mount(opened)
    try {
        val program = core.calling {
            val program = Core.BundleProgram.owned()
            val status = arena.call(Core.BundleProgramCreateFrame) {
                allocator.copyFrom(core.allocator)
                request = arena.allocate(Core.BundleProgramRequest).apply {
                    processor = core.processor
                    this.bundle = opened
                    arena.put(this.entryUri, named)
                    val language = if (named.isEmpty()) bundle.info.entrypointLanguage else ProgramLanguage.NONE
                    val xpath = language == ProgramLanguage.XPATH ||
                        (language == ProgramLanguage.NONE && entry.kind == BundleEntryKind.XPATH)
                    if (xpath && entry.encoding != BundleEntryEncoding.SXMLC && variables.isNotEmpty()) {
                        val names = variables.keys.map { core.internName(this@calling, it) }.toIntArray()
                        core.declareVariables(arena, names, variableDeclarations)
                    }
                    errorRecord = record.coreAddress
                }.coreAddress
                this.program = program.coreAddress
            }.returned
            if (status == CoreEnum.Status.INVALID_ARGUMENT) {
                throw bundleFailure(status, "bundle entry is not a runnable XPath, XQuery, or XSLT program")
            }
            check(status)
            program
        }
        try {
            val contextValue = if (context == null) null else input(context, made).sequence()
            when (program.language) {
                CoreEnum.ProgramLanguage.XPATH -> {
                    val loaded = program.expression
                    program.expression = 0L
                    val (expression, names) = core.calling { core.expressionOf(this, loaded) }
                    try {
                        val values = names.map { name ->
                            if (variables.containsKey(name)) input(variables[name], made).sequence() else null
                        }
                        evaluateValue(expression, contextValue, values)
                    } finally {
                        expression.release()
                    }
                }
                CoreEnum.ProgramLanguage.XQUERY -> {
                    val query = CoreQuery(core, program.query)
                    program.query = 0L
                    try {
                        Value(this, evaluateQuery(query, contextValue, inputs(variables, made), false, sideResults))
                    } finally {
                        query.release()
                    }
                }
                CoreEnum.ProgramLanguage.XSLT -> {
                    val stylesheet = CoreStylesheet(core, program.stylesheet)
                    program.stylesheet = 0L
                    try {
                        val inputs = TransformInputs(
                            context = contextValue,
                            selection = contextValue,
                            stylesheetParameters = inputs(variables, made),
                            templateParameters = emptyMap(),
                            tunnelParameters = emptyMap(),
                            arguments = emptyList(),
                            modeName = null,
                            templateName = null,
                            functionName = null,
                            baseOutputUri = "",
                            serializationOptions = null,
                            invocationKind = CoreEnum.XsltInvocationKind.APPLY_TEMPLATES,
                            delivery = CoreEnum.XsltResultDelivery.RAW,
                            resultDocumentDelivery = CoreEnum.XsltResultDelivery.RAW,
                            selectsUnnamedMode = false,
                            streamedSourceUri = null,
                            writesDocuments = false,
                        )
                        transformWith(stylesheet, inputs, null, sideResults).first
                    } finally {
                        stylesheet.release()
                    }
                }
                else -> throw bundleFailure(
                    CoreEnum.Status.INVALID_ARGUMENT,
                    "Schematron bundle entries return a validation report; use mountBundle and loadSchematron",
                )
            }
        } finally {
            core.calling { arena.call(Core.BundleProgramDestroyFrame) { this.program = program.coreAddress } }
        }
    } finally {
        core.mount(previous)
        for (value in made) {
            value.close()
        }
        for (result in sideResults) {
            result.closeValues()
        }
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
    val core = state.processor
    val written = request
    core.calling {
        val (entries, elements) = arena.array(Core.BundleWriteEntry, written.entries.size)
        for ((element, entry) in elements.zip(written.entries)) {
            arena.put(element.path, entry.path)
            arena.put(element.uri, entry.uri)
            arena.put(element.mediaType, entry.mediaType)
            arena.put(element.phase, entry.phase)
            element.kind = entry.kind.ordinal
            element.encoding = entry.encoding.ordinal
            arena.put(element.content, entry.content)
        }
        val writeRequest = arena.allocate(Core.BundleWriteRequest).apply {
            allocator.copyFrom(core.allocator)
            compression = written.compression.ordinal
            arena.put(name, written.name)
            arena.put(baseUri, written.baseUri)
            arena.put(entrypointUri, written.entrypointUri)
            entrypointLanguage = written.entrypointLanguage.ordinal
            this.entries = entries
            entryCount = written.entries.size.toLong()
        }
        core.writing(this, null) { stream ->
            writeRequest.outputStream.copyFrom(stream)
            arena.call(Core.BundleWriteFrame) { this.request = writeRequest.coreAddress }.returned
        }
    }
}
