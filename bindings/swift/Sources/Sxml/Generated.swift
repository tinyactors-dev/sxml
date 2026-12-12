// Generated from bindings/host/api.xml by bindings/host/api-generate.xq.
// Do not edit by hand; regenerate via bindings/host/check-api.mjs --update.

/// The status of a failure (include/sxml/status.h), by the names of
/// `sxml_status` without the `SXML_STATUS_` prefix.
public enum Status: String, Sendable, CaseIterable {
    /// The operation succeeded.
    case ok = "OK"
    /// An argument violated the function's preconditions.
    case invalidArgument = "INVALID_ARGUMENT"
    /// Caller-provided memory is smaller than required.
    case insufficientMemory = "INSUFFICIENT_MEMORY"
    /// Caller-provided memory does not meet alignment requirements.
    case misalignedMemory = "MISALIGNED_MEMORY"
    /// A fixed-capacity buffer or table was exhausted.
    case capacityExceeded = "CAPACITY_EXCEEDED"
    /// A configured safety limit (such as evaluation step count or nesting depth) was reached.
    case limitExceeded = "LIMIT_EXCEEDED"
    /// The processor's allocator could not satisfy an allocation.
    case outOfMemory = "OUT_OF_MEMORY"
    /// A size calculation overflowed.
    case arithmeticOverflow = "ARITHMETIC_OVERFLOW"
    /// An index exceeded the valid range.
    case indexOutOfRange = "INDEX_OUT_OF_RANGE"
    /// Input ended before a construct was complete.
    case unexpectedEndOfInput = "UNEXPECTED_END_OF_INPUT"
    /// Input was not well-formed XML, EXI, or schema syntax.
    case malformedInput = "MALFORMED_INPUT"
    /// Input bytes were not valid UTF-8.
    case invalidUTF8 = "INVALID_UTF8"
    /// The operation needs an optional feature or schema that is not enabled.
    case unsupportedFeature = "UNSUPPORTED_FEATURE"
    /// A host resolver, output writer, or byte reader reported failure or threw an exception.
    case inputOutputFailed = "INPUT_OUTPUT_FAILED"
    /// A static compilation error occurred in XPath, XQuery, XSLT, XSD, or Schematron.
    case staticError = "STATIC_ERROR"
    /// A dynamic runtime error occurred during evaluation or transformation.
    case dynamicError = "DYNAMIC_ERROR"
    /// A static or dynamic XDM type mismatch occurred.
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
    /// An XML document for fn:doc, fn:doc-available, fn:document, xsl:source-document, or Schematron includes.
    case xmlDocument = "xml-document"
    /// A text resource for fn:unparsed-text, fn:unparsed-text-lines, or fn:json-doc.
    case text = "text"
    /// A binary resource for fn:unparsed-binary.
    case binary = "binary"
    /// A document or item collection for fn:collection.
    case collection = "collection"
    /// A sequence of URIs for fn:uri-collection.
    case uriCollection = "uri-collection"
    /// An XQuery library module resolved for import module.
    case xqueryModule = "xquery-module"
    /// An XSLT stylesheet module resolved for xsl:include or xsl:import.
    case xsltModule = "xslt-module"
    /// An XSLT package resolved for xsl:use-package.
    case xsltPackage = "xslt-package"
    /// An XSD schema document resolved for xs:include, xs:import, or import schema.
    case schemaDocument = "schema-document"
    /// An external DTD subset or external entity referenced by an XML document.
    case externalEntity = "external-entity"
    /// An IANA TZif zone file or zone table under urn:sxml:timezone-data:.
    case timezoneData = "timezone-data"
    /// The Unicode DUCET or CLDR collation table for UCA collations.
    case collationData = "collation-data"
    /// A Unicode CLDR locale or RBNF file under urn:sxml:locale-data:.
    case localeData = "locale-data"
    /// A stop-word list resolved for XQuery Full Text.
    case fullTextStopWords = "full-text-stop-words"
    /// A thesaurus document resolved for XQuery Full Text.
    case fullTextThesaurus = "full-text-thesaurus"
    /// An XML Schema document identified by an EXI stream's schemaId.
    case exiSchema = "exi-schema"
}

/// How the validation root is validated (XSD 1.1 Part 1, 5.2), by the
/// values of `sxml_validation_mode`.
public enum ValidationMode: UInt32, Sendable, CaseIterable {
    /// Require a matching global element declaration or governing type.
    case strict = 0
    /// Validate when a declaration is found; otherwise mark validity not-known.
    case lax = 1
}

/// The validity of the validation root (Part 1, 3.3.5.1), by the names of
/// the JavaScript package.
public enum Validity: String, Sendable, CaseIterable {
    /// The document or node satisfied the schema.
    case valid = "valid"
    /// The document or node violated one or more schema constraints.
    case invalid = "invalid"
    /// No declaration governed the root in lax mode.
    case notKnown = "not-known"
}

/// How a result reaches you (XSLT 4.0, 2.4.6), by the values of
/// `sxml_xslt_result_delivery`.
public enum ResultDelivery: UInt32, Sendable, CaseIterable {
    /// Return the raw XDM result sequence without wrapping in a document node.
    case raw = 1
    /// Return the result as a constructed XDM document node.
    case tree = 2
    /// Serialize the result into the processor output buffer or configured output writer.
    case serialized = 3
}

/// How EXI events and values are laid out (EXI 1.0, 5.4), by the
/// values of `sxml_exi_alignment`.
public enum ExiAlignment: UInt32, Sendable, CaseIterable {
    /// Pack events at bit granularity for compact streams.
    case bitPacked = 0
    /// Align each event to a byte boundary.
    case byteAlignment = 1
    /// Reorder channels for external compression without applying DEFLATE.
    case preCompression = 2
    /// Apply EXI channel reordering and DEFLATE compression.
    case compression = 3
}

/// Whether parsed nodes retain line and column numbers, by the values
/// of `sxml_source_location_policy`.
public enum SourceLocationPolicy: UInt32, Sendable, CaseIterable {
    /// Keep source locations when features such as Schematron or validation need them.
    case automatic = 0
    /// Always record line and column numbers on parsed nodes.
    case always = 1
    /// Never record line and column numbers on parsed nodes.
    case never = 2
}

/// Language stored in a precompiled .sxmlc container (`sxml_program_language`).
public enum ProgramLanguage: String, Sendable, CaseIterable {
    /// No language.
    case none = "none"
    /// Precompiled XPath 4.0 expression.
    case xpath = "xpath"
    /// Precompiled XQuery 4.0 main module.
    case xquery = "xquery"
    /// Precompiled XSLT 4.0 stylesheet.
    case xslt = "xslt"
    /// Precompiled ISO Schematron schema.
    case schematron = "schematron"
}

/// Executable code format in a .sxmlc container (`sxml_program_code_format`).
public enum ProgramCodeFormat: String, Sendable, CaseIterable {
    /// No code format.
    case none = "none"
    /// Post-pass ANF IR container.
    case ir = "ir"
    /// Linear register bytecode container.
    case bytecode = "bytecode"
}

/// Output format of bytecode disassembly, by the values of `sxml_program_disassembly_format`.
public enum ProgramDisassemblyFormat: UInt32, Sendable, CaseIterable {
    /// Human-readable instruction listing.
    case text = 0
    /// Structured RFC 8259 JSON disassembly.
    case json = 1
    /// Structured XML disassembly.
    case xml = 2
}

/// Logical role of a bundle entry (`sxml_bundle_entry_kind`).
public enum BundleEntryKind: String, Sendable, CaseIterable {
    /// Unrecognized entry kind.
    case none = "none"
    /// XPath 4.0 expression.
    case xpath = "xpath"
    /// XQuery 4.0 main module.
    case xquery = "xquery"
    /// XSLT 4.0 stylesheet.
    case xslt = "xslt"
    /// ISO Schematron schema.
    case schematron = "schematron"
    /// XML or EXI document.
    case xml = "xml"
    /// JSON document.
    case json = "json"
    /// Plain text resource.
    case text = "text"
    /// Binary resource.
    case binary = "binary"
    /// XSD 1.1 schema document.
    case schema = "schema"
    /// Invisible XML grammar.
    case ixml = "ixml"
    /// IANA timezone data.
    case timezoneData = "timezone-data"
    /// UCA collation data.
    case collationData = "collation-data"
    /// CLDR locale data.
    case localeData = "locale-data"
}

/// Payload encoding of a bundle entry (`sxml_bundle_entry_encoding`).
public enum BundleEntryEncoding: String, Sendable, CaseIterable {
    /// Raw source or data bytes.
    case raw = "raw"
    /// Precompiled .sxmlc bytecode container.
    case sxmlc = "sxmlc"
    /// EXI 1.0 stream with $EXI cookie.
    case exi = "exi"
}

/// Outer archive compression when writing a bundle (`sxml_bundle_compression`).
public enum BundleCompression: UInt32, Sendable, CaseIterable {
    /// Uncompressed .fast bundle (zero-copy mmap / C embedding).
    case none = 0
    /// Compressed .fast bundle (RFC 1952 gzip, default).
    case gzip = 1
}

