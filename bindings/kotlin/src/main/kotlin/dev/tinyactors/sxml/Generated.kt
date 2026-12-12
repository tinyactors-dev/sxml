// Generated from bindings/host/api.xml by bindings/host/api-generate.xq.
// Do not edit by hand; regenerate via bindings/host/check-api.mjs --update.
package dev.tinyactors.sxml

/** The status of a failed call: the names of `sxml_status` in order. */
enum class Status {
    /** The operation succeeded. */
    OK,
    /** An argument violated the function's preconditions. */
    INVALID_ARGUMENT,
    /** Caller-provided memory is smaller than required. */
    INSUFFICIENT_MEMORY,
    /** Caller-provided memory does not meet alignment requirements. */
    MISALIGNED_MEMORY,
    /** A fixed-capacity buffer or table was exhausted. */
    CAPACITY_EXCEEDED,
    /** A configured safety limit (such as evaluation step count or nesting depth) was reached. */
    LIMIT_EXCEEDED,
    /** The processor's allocator could not satisfy an allocation. */
    OUT_OF_MEMORY,
    /** A size calculation overflowed. */
    ARITHMETIC_OVERFLOW,
    /** An index exceeded the valid range. */
    INDEX_OUT_OF_RANGE,
    /** Input ended before a construct was complete. */
    UNEXPECTED_END_OF_INPUT,
    /** Input was not well-formed XML, EXI, or schema syntax. */
    MALFORMED_INPUT,
    /** Input bytes were not valid UTF-8. */
    INVALID_UTF8,
    /** The operation needs an optional feature or schema that is not enabled. */
    UNSUPPORTED_FEATURE,
    /** A host resolver, output writer, or byte reader reported failure or threw an exception. */
    INPUT_OUTPUT_FAILED,
    /** A static compilation error occurred in XPath, XQuery, XSLT, XSD, or Schematron. */
    STATIC_ERROR,
    /** A dynamic runtime error occurred during evaluation or transformation. */
    DYNAMIC_ERROR,
    /** A static or dynamic XDM type mismatch occurred. */
    TYPE_ERROR,
    ;

    internal companion object {
        fun of(number: Int): Status = entries.getOrElse(number) { INVALID_ARGUMENT }
    }
}

/** What a resource request is for: `sxml_resource_kind` in order. */
enum class ResourceKind {
    /** An XML document for fn:doc, fn:doc-available, fn:document, xsl:source-document, or Schematron includes. */
    XML_DOCUMENT,
    /** A text resource for fn:unparsed-text, fn:unparsed-text-lines, or fn:json-doc. */
    TEXT,
    /** A binary resource for fn:unparsed-binary. */
    BINARY,
    /** A document or item collection for fn:collection. */
    COLLECTION,
    /** A sequence of URIs for fn:uri-collection. */
    URI_COLLECTION,
    /** An XQuery library module resolved for import module. */
    XQUERY_MODULE,
    /** An XSLT stylesheet module resolved for xsl:include or xsl:import. */
    XSLT_MODULE,
    /** An XSLT package resolved for xsl:use-package. */
    XSLT_PACKAGE,
    /** An XSD schema document resolved for xs:include, xs:import, or import schema. */
    SCHEMA_DOCUMENT,
    /** An external DTD subset or external entity referenced by an XML document. */
    EXTERNAL_ENTITY,
    /** An IANA TZif zone file or zone table under urn:sxml:timezone-data:. */
    TIMEZONE_DATA,
    /** The Unicode DUCET or CLDR collation table for UCA collations. */
    COLLATION_DATA,
    /** A Unicode CLDR locale or RBNF file under urn:sxml:locale-data:. */
    LOCALE_DATA,
    /** A stop-word list resolved for XQuery Full Text. */
    FULL_TEXT_STOP_WORDS,
    /** A thesaurus document resolved for XQuery Full Text. */
    FULL_TEXT_THESAURUS,
    /** An XML Schema document identified by an EXI stream's schemaId. */
    EXI_SCHEMA,
    ;

    internal companion object {
        fun of(number: Int): ResourceKind = entries.getOrElse(number) { XML_DOCUMENT }
    }
}

/** How the validation root is assessed: `sxml_validation_mode` in order. */
enum class ValidationMode {
    /** Require a matching global element declaration or governing type. */
    STRICT,
    /** Validate when a declaration is found; otherwise mark validity not-known. */
    LAX,
}

/** The validity of the validation root: `sxml_validity` in order. */
enum class Validity {
    /** The document or node satisfied the schema. */
    VALID,
    /** The document or node violated one or more schema constraints. */
    INVALID,
    /** No declaration governed the root in lax mode. */
    NOT_KNOWN,
    ;

    internal companion object {
        fun of(number: Int): Validity = entries.getOrElse(number) { INVALID }
    }
}

/** How an XSLT result reaches you: `sxml_xslt_result_delivery` values. */
enum class ResultDelivery(internal val number: Int) {
    /** Serialize the result into the processor output buffer or configured output writer. */
    SERIALIZED(3),
    /** Return the raw XDM result sequence without wrapping in a document node. */
    RAW(1),
    /** Return the result as a constructed XDM document node. */
    TREE(2),
}

/** How EXI events and values are laid out: `sxml_exi_alignment` in order. */
enum class ExiAlignment {
    /** Pack events at bit granularity for compact streams. */
    BIT_PACKED,
    /** Align each event to a byte boundary. */
    BYTE_ALIGNMENT,
    /** Reorder channels for external compression without applying DEFLATE. */
    PRE_COMPRESSION,
    /** Apply EXI channel reordering and DEFLATE compression. */
    COMPRESSION,
}

/** Whether parsed nodes retain line and column numbers: `sxml_source_location_policy` in order. */
enum class SourceLocationPolicy {
    /** Keep source locations when features such as Schematron or validation need them. */
    AUTOMATIC,
    /** Always record line and column numbers on parsed nodes. */
    ALWAYS,
    /** Never record line and column numbers on parsed nodes. */
    NEVER,
}

/** Language stored in a precompiled .sxmlc container: `sxml_program_language` in order. */
enum class ProgramLanguage {
    /** No language. */
    NONE,
    /** Precompiled XPath 4.0 expression. */
    XPATH,
    /** Precompiled XQuery 4.0 main module. */
    XQUERY,
    /** Precompiled XSLT 4.0 stylesheet. */
    XSLT,
    /** Precompiled ISO Schematron schema. */
    SCHEMATRON,
    ;

    internal companion object {
        fun of(number: Int): ProgramLanguage = entries.getOrElse(number) { NONE }
    }
}

/** Executable code format in a .sxmlc container: `sxml_program_code_format` in order. */
enum class ProgramCodeFormat {
    /** No code format. */
    NONE,
    /** Post-pass ANF IR container. */
    IR,
    /** Linear register bytecode container. */
    BYTECODE,
    ;

    internal companion object {
        fun of(number: Int): ProgramCodeFormat = entries.getOrElse(number) { NONE }
    }
}

/** Output format of bytecode disassembly: `sxml_program_disassembly_format` in order. */
enum class ProgramDisassemblyFormat {
    /** Human-readable instruction listing. */
    TEXT,
    /** Structured RFC 8259 JSON disassembly. */
    JSON,
    /** Structured XML disassembly. */
    XML,
}

/** Logical role of a bundle entry: `sxml_bundle_entry_kind` in order. */
enum class BundleEntryKind {
    /** Unrecognized entry kind. */
    NONE,
    /** XPath 4.0 expression. */
    XPATH,
    /** XQuery 4.0 main module. */
    XQUERY,
    /** XSLT 4.0 stylesheet. */
    XSLT,
    /** ISO Schematron schema. */
    SCHEMATRON,
    /** XML or EXI document. */
    XML,
    /** JSON document. */
    JSON,
    /** Plain text resource. */
    TEXT,
    /** Binary resource. */
    BINARY,
    /** XSD 1.1 schema document. */
    SCHEMA,
    /** Invisible XML grammar. */
    IXML,
    /** IANA timezone data. */
    TIMEZONE_DATA,
    /** UCA collation data. */
    COLLATION_DATA,
    /** CLDR locale data. */
    LOCALE_DATA,
    ;

    internal companion object {
        fun of(number: Int): BundleEntryKind = entries.getOrElse(number) { NONE }
    }
}

/** Payload encoding of a bundle entry: `sxml_bundle_entry_encoding` in order. */
enum class BundleEntryEncoding {
    /** Raw source or data bytes. */
    RAW,
    /** Precompiled .sxmlc bytecode container. */
    SXMLC,
    /** EXI 1.0 stream with $EXI cookie. */
    EXI,
}

/** Outer archive compression when writing a bundle: `sxml_bundle_compression` in order. */
enum class BundleCompression {
    /** Uncompressed .fast bundle (zero-copy mmap / C embedding). */
    NONE,
    /** Compressed .fast bundle (RFC 1952 gzip, default). */
    GZIP,
}

/** Values of `sxml_host_side_result_kind`. */
internal object SideResultKind {
    const val UPDATED_TREE = 0
    const val PUT_DOCUMENT = 1
    const val RESULT_DOCUMENT = 2
    const val MESSAGE = 3
    const val SCHEMA_REPORT = 4
}

