// Generated from bindings/host/api.xml by bindings/host/api-generate.xq.
// Do not edit by hand; regenerate via bindings/host/check-api.mjs --update.

/// The status of a failure (include/sxml/status.h), by the names of
/// `sxml_status` without the `SXML_STATUS_` prefix.
public enum Status: String, Sendable, CaseIterable {
    case ok = "OK"
    case invalidArgument = "INVALID_ARGUMENT"
    case insufficientMemory = "INSUFFICIENT_MEMORY"
    case misalignedMemory = "MISALIGNED_MEMORY"
    case capacityExceeded = "CAPACITY_EXCEEDED"
    case limitExceeded = "LIMIT_EXCEEDED"
    case outOfMemory = "OUT_OF_MEMORY"
    case arithmeticOverflow = "ARITHMETIC_OVERFLOW"
    case indexOutOfRange = "INDEX_OUT_OF_RANGE"
    case unexpectedEndOfInput = "UNEXPECTED_END_OF_INPUT"
    case malformedInput = "MALFORMED_INPUT"
    case invalidUTF8 = "INVALID_UTF8"
    case unsupportedFeature = "UNSUPPORTED_FEATURE"
    case inputOutputFailed = "INPUT_OUTPUT_FAILED"
    case staticError = "STATIC_ERROR"
    case dynamicError = "DYNAMIC_ERROR"
    case typeError = "TYPE_ERROR"
    /// A name this package does not know (the set is closed; it cannot
    /// happen unless the library is newer than the package).
    case unknown = "UNKNOWN"

    /// The name as `sxml_status_name` gives it without its prefix, such
    /// as "DYNAMIC_ERROR".
    public var name: String { rawValue }
}

/// What a resolver is asked for, by the JavaScript package's names, in
/// the order of `sxml_resource_kind`.
public enum ResourceKind: String, Sendable, CaseIterable {
    case xmlDocument = "xml-document"
    case text = "text"
    case binary = "binary"
    case collection = "collection"
    case uriCollection = "uri-collection"
    case xqueryModule = "xquery-module"
    case xsltModule = "xslt-module"
    case xsltPackage = "xslt-package"
    case schemaDocument = "schema-document"
    case externalEntity = "external-entity"
    case timezoneData = "timezone-data"
    case collationData = "collation-data"
    case localeData = "locale-data"
    case fullTextStopWords = "full-text-stop-words"
    case fullTextThesaurus = "full-text-thesaurus"
    case exiSchema = "exi-schema"
}

/// How the validation root is validated (XSD 1.1 Part 1, 5.2), by the
/// values of `sxml_validation_mode`.
public enum ValidationMode: UInt32, Sendable, CaseIterable {
    case strict = 0
    case lax = 1
}

/// The validity of the validation root (Part 1, 3.3.5.1), by the names of
/// the JavaScript package.
public enum Validity: String, Sendable, CaseIterable {
    case valid = "valid"
    case invalid = "invalid"
    case notKnown = "not-known"
}

/// How a result reaches you (XSLT 4.0, 2.4.6), by the values of
/// `sxml_xslt_result_delivery`.
public enum ResultDelivery: UInt32, Sendable, CaseIterable {
    case raw = 1
    case tree = 2
    case serialized = 3
}

/// How EXI events and values are laid out (EXI 1.0, 5.4), by the
/// values of `sxml_exi_alignment`.
public enum ExiAlignment: UInt32, Sendable, CaseIterable {
    case bitPacked = 0
    case byteAlignment = 1
    case preCompression = 2
    case compression = 3
}

/// Whether parsed nodes retain line and column numbers, by the values
/// of `sxml_source_location_policy`.
public enum SourceLocationPolicy: UInt32, Sendable, CaseIterable {
    case automatic = 0
    case always = 1
    case never = 2
}

/// Language stored in a precompiled .sxmlc container (`sxml_program_language`).
public enum ProgramLanguage: String, Sendable, CaseIterable {
    case none = "none"
    case xpath = "xpath"
    case xquery = "xquery"
    case xslt = "xslt"
    case schematron = "schematron"
}

/// Executable code format in a .sxmlc container (`sxml_program_code_format`).
public enum ProgramCodeFormat: String, Sendable, CaseIterable {
    case none = "none"
    case ir = "ir"
    case bytecode = "bytecode"
}

/// Output format of bytecode disassembly, by the values of `sxml_program_disassembly_format`.
public enum ProgramDisassemblyFormat: UInt32, Sendable, CaseIterable {
    case text = 0
    case json = 1
    case xml = 2
}

/// Logical role of a bundle entry (`sxml_bundle_entry_kind`).
public enum BundleEntryKind: String, Sendable, CaseIterable {
    case none = "none"
    case xpath = "xpath"
    case xquery = "xquery"
    case xslt = "xslt"
    case schematron = "schematron"
    case xml = "xml"
    case json = "json"
    case text = "text"
    case binary = "binary"
    case schema = "schema"
    case ixml = "ixml"
    case timezoneData = "timezone-data"
    case collationData = "collation-data"
    case localeData = "locale-data"
}

/// Payload encoding of a bundle entry (`sxml_bundle_entry_encoding`).
public enum BundleEntryEncoding: String, Sendable, CaseIterable {
    case raw = "raw"
    case sxmlc = "sxmlc"
    case exi = "exi"
}

/// Outer archive compression when writing a bundle (`sxml_bundle_compression`).
public enum BundleCompression: UInt32, Sendable, CaseIterable {
    case none = 0
    case gzip = 1
}

