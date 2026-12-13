package dev.tinyactors.sxml

import java.io.InputStream

/** A resource sxml asks for: fn:doc, fn:unparsed-text, a module, data.
 *  [ResourceKind] is generated in Generated.kt from bindings/host/api.xml. */
data class ResourceRequest(
    val kind: ResourceKind,
    /** The URI reference as written, before resolution. */
    val uriReference: String,
    /** The reference resolved against the base URI. */
    val absoluteUri: String,
)

/** A resolver's answer: the resource's text (written as UTF-8) or bytes,
 *  or its bytes a part at a time ([Chunks]). */
sealed class Resource {
    class Text(val text: String) : Resource()

    class Bytes(val bytes: ByteArray) : Resource()

    /**
     * An XML document's bytes a part at a time, read as the document is
     * parsed, so a document XSLT streams (`transform(streamedSource =)`,
     * xsl:source-document streamable="yes") is never whole in memory;
     * fn:doc reads it whole first. For the other resource kinds it is read
     * whole. What reading it throws stops the call, which rethrows it.
     */
    class Chunks private constructor(val chunks: Sequence<ByteArray>, private val input: InputStream?) :
        Resource() {
        constructor(chunks: Sequence<ByteArray>) : this(chunks, null)

        /** The bytes of an input stream, read [chunkByteCount] at a time
         *  and closed when sxml no longer reads them. */
        constructor(input: InputStream, chunkByteCount: Int = 65536) : this(input.chunks(chunkByteCount), input)

        internal fun close() {
            input?.close()
        }
    }
}

/**
 * Answers resource requests: a [Resource], or null when it has none.
 *
 * It runs during a call on its processor, on the calling thread, and must
 * not use that processor (D71); doing so is [IllegalStateException]. What
 * it throws stops the call, which rethrows the same exception.
 */
fun interface Resolver {
    fun resolve(request: ResourceRequest): Resource?
}

/**
 * The DUCET the uca-collation feature reads (D213), asked for as
 * [ResourceKind.COLLATION_DATA] when the resolver has no answer.
 */
sealed class CollationData {
    /** The copy shipped beside the library: the class path resource
     *  `dev/tinyactors/sxml/allkeys.txt`. Without it, UCA collations fall
     *  back as the feature says. */
    data object Bundled : CollationData()

    /** None: UCA collation URIs fall back. */
    data object None : CollationData()

    /** The DUCET's text (allkeys.txt) as bytes. */
    class Bytes(val bytes: ByteArray) : CollationData()
}
