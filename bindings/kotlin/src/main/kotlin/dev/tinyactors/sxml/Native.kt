package dev.tinyactors.sxml

import java.lang.ref.PhantomReference
import java.lang.ref.ReferenceQueue
import java.util.Collections
import java.util.IdentityHashMap
import java.util.concurrent.atomic.AtomicBoolean

/*
 * The JNI side of the binding (docs/GLOSSARY.md, "jni_glue" and
 * "native_request"; D238): the entry points of src/main/c/sxml_kotlin_jni.c
 * and the request objects they take. Every entry point takes one request,
 * reads its inputs and writes back what the call made (a handle, the
 * error, an output) into the same object. Text crosses as UTF-8 byte
 * arrays, never as jstring: JNI's modified UTF-8 differs from UTF-8 for
 * U+0000 and supplementary characters.
 *
 * The glue looks the fields up by these names when a processor is made
 * (sxml_kotlin_field_table), so a field renamed here must be renamed
 * there. All fields are @JvmField, so that JNI sees them as fields.
 */

/** The failure a call writes back: sxml_host_error (bindings/host). */
internal class NativeError {
    @JvmField var status: Int = 0
    @JvmField var codeNamespaceUri: ByteArray? = null
    @JvmField var codeLocalName: ByteArray? = null
    @JvmField var codeNamespacePrefix: ByteArray? = null
    @JvmField var description: ByteArray? = null
    @JvmField var sourceName: ByteArray? = null
    @JvmField var lineNumber: Int = 0
    @JvmField var columnNumber: Int = 0

    fun toException(): SxmlException {
        val namespaceUri = text(codeNamespaceUri)
        val localName = text(codeLocalName)
        val statusValue = Status.of(status)
        return SxmlException(
            status = statusValue,
            code = SxmlException.codeOf(namespaceUri, localName, text(codeNamespacePrefix)),
            codeNamespaceUri = namespaceUri,
            codeLocalName = localName,
            description = if (statusValue == Status.OUT_OF_MEMORY && description == null) "Out of memory" else text(description),
            sourceName = text(sourceName),
            lineNumber = lineNumber,
            columnNumber = columnNumber,
        )
    }

    private fun text(bytes: ByteArray?): String = bytes?.decodeToString() ?: ""
}

/** What every request has: the glue's processor, the handle the call
 *  made (0 when it failed), and its failure. */
internal open class NativeRequest(
    @JvmField var processor: Long = 0,
) {
    @JvmField var handle: Long = 0
    @JvmField val error = NativeError()
}

/** The library: its version and optional features (no processor). */
internal class LibraryRequest : NativeRequest() {
    @JvmField var version: ByteArray? = null
    @JvmField var features: Array<ByteArray>? = null
}

/** processorCreate, processorDestroy and liveAllocationCount. */
internal class ProcessorRequest(processor: Long = 0) : NativeRequest(processor) {
    @JvmField var failingAllocationNumber: Int = 0
    @JvmField var featureMask: Int = 0
    @JvmField var locations: Int = 0
    @JvmField var stepLimit: Long = 0
    /** The state whose resolve method the glue calls. */
    @JvmField var state: ProcessorState? = null
    /** Written: the live (or leaked) allocation count. */
    @JvmField var allocationCount: Int = 0
}

/** parse (text the document, uri its URI) and string (text). */
internal class TextRequest(processor: Long, @JvmField val text: ByteArray, @JvmField val uri: ByteArray) :
    NativeRequest(processor)

/** compile and queryCompile. namespaces: prefix and URI, in pairs;
 *  variables: namespace URI and local name, in pairs (empty for a query). */
internal class CompileRequest(
    processor: Long,
    @JvmField val expressionText: ByteArray,
    @JvmField val baseUri: ByteArray,
    @JvmField val namespaces: Array<ByteArray>,
    @JvmField val variables: Array<ByteArray>,
) : NativeRequest(processor) {
    /** Written by queryCompile: the body is an updating expression. */
    @JvmField var isUpdating: Boolean = false
}

/** evaluate: value handles, 0 for an absent context or an unbound
 *  variable. */
internal class EvaluateRequest(
    processor: Long,
    @JvmField val expression: Long,
    @JvmField val context: Long,
    @JvmField val variableValues: LongArray,
) : NativeRequest(processor)

/** serialize: options 0 for the adaptive method. */
internal open class SerializeRequest(processor: Long, @JvmField val value: Long, @JvmField val options: Long) :
    NativeRequest(processor) {
    @JvmField var output: ByteArray? = null
}

/** release: a handle of a kind (HandleKind). */
internal class ReleaseRequest(processor: Long, @JvmField val kind: Int, @JvmField val target: Long) :
    NativeRequest(processor)

/**
 * The side results a call writes back (sxml_host_side_result_list), flat:
 * per side result one kind, three texts (uri, text, code), two value
 * handles (0 for none; the binding adopts them) and three numbers (line,
 * column, isTerminating). Null when the call had none.
 */
internal class NativeSideResults {
    @JvmField var kinds: IntArray? = null
    @JvmField var texts: Array<ByteArray>? = null
    @JvmField var values: LongArray? = null
    @JvmField var numbers: IntArray? = null
}

/** A request whose call writes side results (D216). */
internal open class SideResultRequest(processor: Long) : NativeRequest(processor) {
    @JvmField val sideResults = NativeSideResults()
}

/** Names bound to values (sxml_host_binding_list): namespace URI and
 *  local name in pairs, and one value handle per name. */
internal class NativeBindings(@JvmField val names: Array<ByteArray>, @JvmField val values: LongArray)

/** queryEvaluate: context 0 for none. */
internal class QueryEvaluateRequest(
    processor: Long,
    @JvmField val query: Long,
    @JvmField val context: Long,
    @JvmField val variables: NativeBindings,
    @JvmField val acceptsPutDocuments: Boolean,
) : SideResultRequest(processor)

/** querySerialize: value with the query's output declarations. */
internal class QuerySerializeRequest(processor: Long, @JvmField val query: Long, value: Long) :
    SerializeRequest(processor, value, 0)

/** stylesheetCompile. */
internal class StylesheetCompileRequest(
    processor: Long,
    @JvmField val stylesheetText: ByteArray,
    @JvmField val baseUri: ByteArray,
    @JvmField val staticParameters: NativeBindings,
) : NativeRequest(processor)

/** transform: sxml_host_transform_request. names: the initial mode,
 *  template and function, namespace URI and local name each (an empty
 *  local name for none). */
internal class TransformRequest(
    processor: Long,
    @JvmField val stylesheet: Long,
    @JvmField val globalContextItem: Long,
    @JvmField val initialMatchSelection: Long,
    @JvmField val stylesheetParameters: NativeBindings,
    @JvmField val templateParameters: NativeBindings,
    @JvmField val tunnelParameters: NativeBindings,
    @JvmField val functionArguments: LongArray,
    @JvmField val baseOutputUri: ByteArray,
    @JvmField val serializationOptions: Long,
    @JvmField val names: Array<ByteArray>,
    @JvmField val invocationKind: Int,
    @JvmField val resultDelivery: Int,
    @JvmField val resultDocumentDelivery: Int,
    @JvmField val selectsUnnamedMode: Boolean,
) : SideResultRequest(processor) {
    /** The absolute URI of a principal source to stream; null for none. */
    @JvmField var streamedSourceUri: ByteArray? = null

    /** Written when the principal result is serialized. */
    @JvmField var output: ByteArray? = null
}

/** setOutput: chunkByteCount > 0 sends serializations to
 *  ProcessorState.routeOutput in chunks of that size; 0 to the
 *  processor's output. */
internal class OutputRequest(processor: Long, @JvmField val chunkByteCount: Int) : NativeRequest(processor)

/** schemaCompile: text and URI in pairs (a null text: the URI is
 *  resolved). The handle is the schema. */
internal class SchemaCompileRequest(
    processor: Long,
    @JvmField val documents: Array<ByteArray?>,
    @JvmField val baseUri: ByteArray,
) : SideResultRequest(processor)

/** schemaValidate: node 0 to validate text. governingType: namespace URI
 *  and local name (an empty local name for none). */
internal class ValidateRequest(
    processor: Long,
    @JvmField val schema: Long,
    @JvmField val node: Long,
    @JvmField val text: ByteArray?,
    @JvmField val documentUri: ByteArray,
    @JvmField val validationMode: Int,
    @JvmField val governingType: Array<ByteArray>,
) : SideResultRequest(processor) {
    /** Written: sxml_validity. */
    @JvmField var validity: Int = 1
}

/** exiEncode and exiParse: shares option fields for both directions. */
internal class ExiRequest(
    processor: Long,
    @JvmField val node: Long,
    @JvmField val data: ByteArray?,
    @JvmField val uri: ByteArray,
    @JvmField val alignment: Int,
    @JvmField val flags: Int,
    @JvmField val blockSize: Int,
    @JvmField val valueMaxLength: Int,
    @JvmField val valuePartitionCapacity: Int,
    @JvmField val schema: Long,
    @JvmField val selfContainedNames: Array<ByteArray>,
) : NativeRequest(processor) {
    /** Written by exiEncode. */
    @JvmField var output: ByteArray? = null
}

/** schematronCompile: compiles a Schematron schema and fills its metadata. */
internal class SchematronCompileRequest(
    processor: Long,
    @JvmField val text: ByteArray?,
    @JvmField val uri: ByteArray,
    @JvmField val baseUri: ByteArray,
    @JvmField val phase: ByteArray,
    @JvmField val parameters: Array<ByteArray>,
) : SideResultRequest(processor) {
    @JvmField var title: ByteArray? = null
    @JvmField var schemaVersion: ByteArray? = null
    @JvmField var schematronEdition: ByteArray? = null
    @JvmField var queryBinding: ByteArray? = null
    @JvmField var effectivePhase: ByteArray? = null
}

/** schematronValidate: validates a node or XML text and writes JSON to output. */
internal class SchematronValidateRequest(
    processor: Long,
    @JvmField val schematron: Long,
    @JvmField val node: Long,
    @JvmField val text: ByteArray?,
    @JvmField val documentUri: ByteArray,
    @JvmField val flags: Int,
) : NativeRequest(processor) {
    /** Written: the JSON validation result. */
    @JvmField var output: ByteArray? = null
}

/** Receives output chunks pushed by the host shim during streaming save/disassemble. */
internal fun interface ProgramChunkSink {
    fun write(chunk: ByteArray)
}

/** programInspect: validates a .sxmlc header and CRC-32 without a processor. */
internal class ProgramInspectRequest(
    @JvmField val image: ByteArray,
) {
    @JvmField var status: Int = 0
    @JvmField var language: Int = 0
    @JvmField var codeFormat: Int = 0
    @JvmField var formatVersion: Int = 0
    @JvmField var requiredOptionalFeaturesMask: Int = 0
    @JvmField var payloadByteCount: Int = 0
    @JvmField var nativeTableFingerprint: Long = 0
    @JvmField var featuresFingerprint: Long = 0
}

/** programLoad: loads a precompiled .sxmlc image for kind (EXPRESSION/QUERY/STYLESHEET/SCHEMATRON). */
internal class ProgramLoadRequest(
    processor: Long,
    @JvmField val kind: Int,
    @JvmField val image: ByteArray,
) : NativeRequest(processor) {
    @JvmField var isUpdating: Boolean = false
    @JvmField var variables: Array<ByteArray>? = null
    @JvmField var title: ByteArray? = null
    @JvmField var schemaVersion: ByteArray? = null
    @JvmField var schematronEdition: ByteArray? = null
    @JvmField var queryBinding: ByteArray? = null
    @JvmField var effectivePhase: ByteArray? = null
}

/** programSave: serializes a compiled program to .sxmlc (buffered or streamed to sink). */
internal class ProgramSaveRequest(
    processor: Long,
    @JvmField val kind: Int,
    @JvmField val target: Long,
    @JvmField val sink: ProgramChunkSink?,
    @JvmField val chunkSize: Int,
) : NativeRequest(processor) {
    @JvmField var output: ByteArray? = null
}

/** programDisassemble: disassembles a compiled program's bytecode (buffered or streamed to sink). */
internal class ProgramDisassembleRequest(
    processor: Long,
    @JvmField val kind: Int,
    @JvmField val target: Long,
    @JvmField val format: Int,
    @JvmField val omitSourceLocations: Boolean,
    @JvmField val omitConstants: Boolean,
    @JvmField val functionIndex: Int,
    @JvmField val sink: ProgramChunkSink?,
    @JvmField val chunkSize: Int,
) : NativeRequest(processor) {
    @JvmField var output: ByteArray? = null
}

/** The kinds of handle a processor makes (sxml_kotlin_handle_kind). */
internal object HandleKind {
    const val VALUE = 0
    const val EXPRESSION = 1
    const val QUERY = 2
    const val STYLESHEET = 3
    const val SCHEMA = 4
    const val SCHEMATRON = 5
}

/** The JNI entry points (sxml_kotlin_jni.c). */
internal object Native {
    init {
        val path = System.getProperty("sxml.library.path")
        if (path != null) {
            System.load(path)
        } else if (!loadBundledNativeLibrary()) {
            System.loadLibrary("sxml_kotlin")
        }
    }

    private fun loadBundledNativeLibrary(): Boolean {
        val vmName = (System.getProperty("java.vm.name") ?: "").lowercase()
        val vendor = (System.getProperty("java.vendor") ?: "").lowercase()
        if (vmName.contains("dalvik") || vendor.contains("android")) {
            return false
        }
        val osName = (System.getProperty("os.name") ?: "").lowercase()
        val archName = (System.getProperty("os.arch") ?: "").lowercase()
        val osKey = when {
            osName.contains("linux") -> "linux"
            osName.contains("mac") || osName.contains("darwin") -> "macos"
            osName.contains("win") -> "windows"
            else -> return false
        }
        val archKey = when (archName) {
            "amd64", "x86_64" -> "x86_64"
            "aarch64", "arm64" -> "aarch64"
            else -> return false
        }
        val fileName = when (osKey) {
            "macos" -> "libsxml_kotlin.dylib"
            "windows" -> "libsxml_kotlin.dll"
            else -> "libsxml_kotlin.so"
        }
        val resourcePath = "META-INF/native/$osKey-$archKey/$fileName"
        val bytes = Native::class.java.classLoader
            ?.getResourceAsStream(resourcePath)
            ?.use { it.readBytes() }
            ?: return false

        val digest = java.security.MessageDigest.getInstance("SHA-256").digest(bytes)
        val hash = buildString(16) {
            for (index in 0 until 8) {
                val value = digest[index].toInt() and 0xFF
                append("0123456789abcdef"[value ushr 4])
                append("0123456789abcdef"[value and 0x0F])
            }
        }
        val baseDir = java.io.File(
            System.getProperty("sxml.cache.dir") ?: System.getProperty("java.io.tmpdir"),
            "sxml-native/$osKey-$archKey-$hash",
        )
        baseDir.mkdirs()
        val cachedFile = java.io.File(baseDir, fileName)
        if (!cachedFile.isFile || cachedFile.length() != bytes.size.toLong()) {
            val stagingFile = java.io.File.createTempFile("sxml-", ".tmp", baseDir)
            try {
                stagingFile.writeBytes(bytes)
                try {
                    java.nio.file.Files.move(
                        stagingFile.toPath(),
                        cachedFile.toPath(),
                        java.nio.file.StandardCopyOption.ATOMIC_MOVE,
                        java.nio.file.StandardCopyOption.REPLACE_EXISTING,
                    )
                } catch (_: java.io.IOException) {
                    if (!cachedFile.isFile || cachedFile.length() != bytes.size.toLong()) {
                        java.nio.file.Files.move(
                            stagingFile.toPath(),
                            cachedFile.toPath(),
                            java.nio.file.StandardCopyOption.REPLACE_EXISTING,
                        )
                    }
                }
            } finally {
                if (stagingFile.exists()) {
                    stagingFile.delete()
                }
            }
        }
        System.load(cachedFile.absolutePath)
        return true
    }

    @JvmStatic external fun library(request: LibraryRequest)

    /** Runs core function number [function] (CoreFunction) on the frame at
     *  [frame] (sxml_kotlin_core.c). Returns sxml_call's status; the
     *  function's own is in the frame. */
    @JvmStatic external fun coreCall(function: Int, frame: Long): Int

    /** The address of a direct buffer's memory. */
    @JvmStatic external fun coreAddress(buffer: java.nio.ByteBuffer): Long

    /** A direct buffer over [byteCount] bytes core keeps valid at [address]. */
    @JvmStatic external fun coreView(address: Long, byteCount: Long): java.nio.ByteBuffer

    /** Fills the sxml_call_target at [target] so that its callbacks run
     *  [callbacks], which it holds by a global reference until
     *  [coreTargetRelease]. */
    @JvmStatic external fun coreTarget(target: Long, callbacks: CoreCallbacks)

    /** Drops the reference [coreTarget] took. */
    @JvmStatic external fun coreTargetRelease(target: Long)

    /** The address of the operations table numbered [operations] (CoreOperations). */
    @JvmStatic external fun coreOperations(operations: Int): Long

    @JvmStatic external fun processorCreate(request: ProcessorRequest)

    @JvmStatic external fun processorDestroy(request: ProcessorRequest)

    @JvmStatic external fun liveAllocationCount(request: ProcessorRequest)

    @JvmStatic external fun setOutput(request: OutputRequest)

    @JvmStatic external fun parse(request: TextRequest)

    @JvmStatic external fun string(request: TextRequest)

    @JvmStatic external fun compile(request: CompileRequest)

    @JvmStatic external fun evaluate(request: EvaluateRequest)

    @JvmStatic external fun serialize(request: SerializeRequest)

    @JvmStatic external fun release(request: ReleaseRequest)

    @JvmStatic external fun queryCompile(request: CompileRequest)

    @JvmStatic external fun queryEvaluate(request: QueryEvaluateRequest)

    @JvmStatic external fun querySerialize(request: QuerySerializeRequest)

    @JvmStatic external fun stylesheetCompile(request: StylesheetCompileRequest)

    @JvmStatic external fun transform(request: TransformRequest)

    @JvmStatic external fun schemaCompile(request: SchemaCompileRequest)

    @JvmStatic external fun schemaValidate(request: ValidateRequest)

    @JvmStatic external fun exiEncode(request: ExiRequest)

    @JvmStatic external fun exiParse(request: ExiRequest)

    @JvmStatic external fun schematronCompile(request: SchematronCompileRequest)

    @JvmStatic external fun schematronValidate(request: SchematronValidateRequest)

    @JvmStatic external fun programInspect(request: ProgramInspectRequest)

    @JvmStatic external fun programLoad(request: ProgramLoadRequest)

    @JvmStatic external fun programSave(request: ProgramSaveRequest)

    @JvmStatic external fun programDisassemble(request: ProgramDisassembleRequest)

    @JvmStatic external fun bundleOpen(request: BundleOpenRequest)

    @JvmStatic external fun bundleDestroy(handle: Long)

    @JvmStatic external fun bundleReadEntry(request: BundleReadEntryRequest)

    @JvmStatic external fun processorMountBundle(request: BundleMountRequest)

    @JvmStatic external fun processorRunBundle(request: BundleRunRequest)

    @JvmStatic external fun bundleWrite(request: BundleWriteRequestNative)
}

internal class BundleOpenRequest(
    @JvmField val archive: ByteArray,
    @JvmField val inspectOnly: Boolean,
    @JvmField val maximumUncompressedByteCount: Int,
) {
    @JvmField var handle: Long = 0L
    @JvmField var status: Int = 0
    @JvmField var name: ByteArray? = null
    @JvmField var baseUri: ByteArray? = null
    @JvmField var entrypointUri: ByteArray? = null
    @JvmField var entrypointLanguage: Int = 0
    @JvmField var requiredOptionalFeaturesMask: Int = 0
    @JvmField var formatVersion: Int = 0
    @JvmField var isCompressed: Boolean = false
    @JvmField var entryPaths: Array<ByteArray>? = null
    @JvmField var entryUris: Array<ByteArray>? = null
    @JvmField var entryMediaTypes: Array<ByteArray>? = null
    @JvmField var entryPhases: Array<ByteArray>? = null
    @JvmField var entryKinds: IntArray? = null
    @JvmField var entryEncodings: IntArray? = null
    @JvmField var entryByteCounts: IntArray? = null
    @JvmField var entryLoaded: BooleanArray? = null
}

internal class BundleReadEntryRequest(
    @JvmField val handle: Long,
    @JvmField val entryIndex: Int,
) {
    @JvmField var status: Int = 0
    @JvmField var bytes: ByteArray? = null
}

internal class BundleMountRequest(
    processor: Long,
    @JvmField val bundleHandle: Long,
) : NativeRequest(processor) {
    @JvmField var status: Int = 0
}

internal class BundleRunRequest(
    processor: Long,
    @JvmField val bundleHandle: Long,
    @JvmField val entryUri: ByteArray?,
    @JvmField val context: Long,
    @JvmField val variables: NativeBindings,
) : NativeRequest(processor)

internal class BundleWriteRequestNative(
    processor: Long,
    @JvmField val compression: Int,
    @JvmField val name: ByteArray,
    @JvmField val baseUri: ByteArray,
    @JvmField val entrypointUri: ByteArray,
    @JvmField val entrypointLanguage: Int,
    @JvmField val entryPaths: Array<ByteArray>,
    @JvmField val entryUris: Array<ByteArray>,
    @JvmField val entryMediaTypes: Array<ByteArray>,
    @JvmField val entryPhases: Array<ByteArray>,
    @JvmField val entryKinds: IntArray,
    @JvmField val entryEncodings: IntArray,
    @JvmField val entryContents: Array<ByteArray>,
) : NativeRequest(processor) {
    @JvmField var output: ByteArray? = null
}

/**
 * The backstop for objects that are never closed, as the JavaScript
 * package's FinalizationRegistry (D238). It is what java.lang.ref.Cleaner
 * does, written out over a PhantomReference and a daemon thread, because
 * Android has Cleaner only from API 33 and the binding's minSdk is 24
 * (D247). An action runs once: on [Registration.clean] (close) or after
 * its owner became unreachable.
 */
internal object NativeCleaner {
    private val queue = ReferenceQueue<Any>()
    private val registrations: MutableSet<Registration> = Collections.synchronizedSet(
        Collections.newSetFromMap(IdentityHashMap()),
    )

    class Registration(owner: Any, private val action: Runnable) : PhantomReference<Any>(owner, queue) {
        private val isDone = AtomicBoolean(false)

        fun clean() {
            if (isDone.compareAndSet(false, true)) {
                registrations.remove(this)
                clear()
                action.run()
            }
        }
    }

    init {
        val thread = Thread({
            while (true) {
                try {
                    (queue.remove() as Registration).clean()
                } catch (_: Throwable) {
                    // An action that fails must not stop the others.
                }
            }
        }, "sxml-cleaner")
        thread.isDaemon = true
        thread.start()
    }

    /** Runs action once, at the latest after owner is unreachable. The
     *  action must not refer to owner. */
    fun register(owner: Any, action: Runnable): Registration {
        val registration = Registration(owner, action)
        registrations.add(registration)
        return registration
    }
}
