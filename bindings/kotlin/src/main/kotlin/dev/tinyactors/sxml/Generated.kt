// Generated from bindings/host/api.xml by bindings/host/api-generate.xq.
// Do not edit by hand; regenerate via bindings/host/check-api.mjs --update.
package dev.tinyactors.sxml

/** The status of a failed call: the names of `sxml_status` in order. */
enum class Status {
    OK,
    INVALID_ARGUMENT,
    INSUFFICIENT_MEMORY,
    MISALIGNED_MEMORY,
    CAPACITY_EXCEEDED,
    LIMIT_EXCEEDED,
    OUT_OF_MEMORY,
    ARITHMETIC_OVERFLOW,
    INDEX_OUT_OF_RANGE,
    UNEXPECTED_END_OF_INPUT,
    MALFORMED_INPUT,
    INVALID_UTF8,
    UNSUPPORTED_FEATURE,
    INPUT_OUTPUT_FAILED,
    STATIC_ERROR,
    DYNAMIC_ERROR,
    TYPE_ERROR,
    ;

    internal companion object {
        fun of(number: Int): Status = entries.getOrElse(number) { INVALID_ARGUMENT }
    }
}

/** What a resource request is for: `sxml_resource_kind` in order. */
enum class ResourceKind {
    XML_DOCUMENT,
    TEXT,
    BINARY,
    COLLECTION,
    URI_COLLECTION,
    XQUERY_MODULE,
    XSLT_MODULE,
    XSLT_PACKAGE,
    SCHEMA_DOCUMENT,
    EXTERNAL_ENTITY,
    TIMEZONE_DATA,
    COLLATION_DATA,
    LOCALE_DATA,
    FULL_TEXT_STOP_WORDS,
    FULL_TEXT_THESAURUS,
    EXI_SCHEMA,
    ;

    internal companion object {
        fun of(number: Int): ResourceKind = entries.getOrElse(number) { XML_DOCUMENT }
    }
}

/** How the validation root is assessed: `sxml_validation_mode` in order. */
enum class ValidationMode {
    STRICT,
    LAX,
}

/** The validity of the validation root: `sxml_validity` in order. */
enum class Validity {
    VALID,
    INVALID,
    NOT_KNOWN,
    ;

    internal companion object {
        fun of(number: Int): Validity = entries.getOrElse(number) { INVALID }
    }
}

/** How an XSLT result reaches you: `sxml_xslt_result_delivery` values. */
enum class ResultDelivery(internal val number: Int) {
    SERIALIZED(3),
    RAW(1),
    TREE(2),
}

/** How EXI events and values are laid out: `sxml_exi_alignment` in order. */
enum class ExiAlignment {
    BIT_PACKED,
    BYTE_ALIGNMENT,
    PRE_COMPRESSION,
    COMPRESSION,
}

/** Whether parsed nodes retain line and column numbers: `sxml_source_location_policy` in order. */
enum class SourceLocationPolicy {
    AUTOMATIC,
    ALWAYS,
    NEVER,
}

/** Language stored in a precompiled .sxmlc container: `sxml_program_language` in order. */
enum class ProgramLanguage {
    NONE,
    XPATH,
    XQUERY,
    XSLT,
    SCHEMATRON,
    ;

    internal companion object {
        fun of(number: Int): ProgramLanguage = entries.getOrElse(number) { NONE }
    }
}

/** Executable code format in a .sxmlc container: `sxml_program_code_format` in order. */
enum class ProgramCodeFormat {
    NONE,
    IR,
    BYTECODE,
    ;

    internal companion object {
        fun of(number: Int): ProgramCodeFormat = entries.getOrElse(number) { NONE }
    }
}

/** Output format of bytecode disassembly: `sxml_program_disassembly_format` in order. */
enum class ProgramDisassemblyFormat {
    TEXT,
    JSON,
    XML,
}

/** Logical role of a bundle entry: `sxml_bundle_entry_kind` in order. */
enum class BundleEntryKind {
    NONE,
    XPATH,
    XQUERY,
    XSLT,
    SCHEMATRON,
    XML,
    JSON,
    TEXT,
    BINARY,
    SCHEMA,
    IXML,
    TIMEZONE_DATA,
    COLLATION_DATA,
    LOCALE_DATA,
    ;

    internal companion object {
        fun of(number: Int): BundleEntryKind = entries.getOrElse(number) { NONE }
    }
}

/** Payload encoding of a bundle entry: `sxml_bundle_entry_encoding` in order. */
enum class BundleEntryEncoding {
    RAW,
    SXMLC,
    EXI,
}

/** Outer archive compression when writing a bundle: `sxml_bundle_compression` in order. */
enum class BundleCompression {
    NONE,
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

