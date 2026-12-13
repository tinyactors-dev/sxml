package dev.tinyactors.sxml

/**
 * The library: `libsxml_kotlin.so`, the sxml library with every optional
 * feature but EXPath File, the host shim and the JNI glue (D238). It
 * loads with the first use of the binding (System.loadLibrary, or
 * System.load of the system property `sxml.library.path`).
 */
object Sxml {
    /** The library version, such as "0.2.0". */
    val version: String

    /** The optional features the library has, by name, in the order of
     *  sxml_all_optional_features() (D189). */
    val features: List<String>

    init {
        CoreArena().use { arena ->
            // sxml_version_text: a NUL-terminated string of static storage.
            val text = arena.call(Core.VersionTextFrame).returned
            val bytes = java.io.ByteArrayOutputStream()
            var offset = 0L
            while (true) {
                val byte = Native.coreView(text + offset, 1).get(0)
                if (byte == 0.toByte()) break
                bytes.write(byte.toInt())
                offset += 1
            }
            version = bytes.toByteArray().decodeToString()
            val all = arena.call(Core.AllOptionalFeaturesFrame).returned
            features = (0 until all.optionalFeatureCount).map { index ->
                val feature = Core.OptionalFeature.of(all.optionalFeatures, index)
                arena.call(Core.OptionalFeatureGetNameFrame) { this.feature.copyFrom(feature) }
                    .returned.toByteArray().decodeToString()
            }
        }
    }

    /** The DUCET shipped beside the library, read once. */
    internal val bundledCollationData: ByteArray? by lazy {
        Sxml::class.java.getResourceAsStream("allkeys.txt")?.use { it.readBytes() }
    }
}
