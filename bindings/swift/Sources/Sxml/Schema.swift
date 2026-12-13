// XSD 1.1 validation (include/sxml/schema.h; D216, D238). Golden:
// bindings/javascript/src/index.ts (compileSchema, Schema,
// schemaReports, SchemaError).
internal import CSxmlHost

/// A schema document: its text, with its URI, or only a URI, which the
/// resolver is asked for (kind `.schemaDocument`).
public enum SchemaDocument: Sendable, Equatable {
    case text(String, uri: String? = nil)
    case bytes([UInt8], uri: String? = nil)
    case resolved(String)
}

/// One error of a compilation or validation (XSD 1.1 Part 1, appendix C).
public struct SchemaReport: Sendable, Equatable {
    /// The constraint name, such as "cvc-complex-type.2.4".
    public let code: String
    public let description: String
    /// The schema document's URI, or the instance's.
    public let sourceName: String
    public let lineNumber: Int
    public let columnNumber: Int
}

/// A schema that does not compile: every report, and the failure, whose
/// code, description and location are the first report's.
public struct SchemaError: Error, CustomStringConvertible, Sendable {
    public let error: SxmlError
    public let reports: [SchemaReport]

    public var description: String { error.message }
}

/// What a validation found. ValidationMode and Validity are generated in
/// Generated.swift from bindings/host/api.xml.
public struct ValidationResult {
    public let validity: Validity
    /// Every error found, in order; empty when valid.
    public let reports: [SchemaReport]
    /// Unless invalid: the validated copy, its elements and attributes
    /// annotated with their types (XDM 4.0, 3.3).
    public let document: Value?
}

extension Processor {
    /// Compiles an XSD 1.1 schema from one schema document's text.
    public func compileSchema(_ text: String, baseURI: String? = nil) throws -> Schema {
        try compileSchema([.text(text)], baseURI: baseURI)
    }

    /// Compiles an XSD 1.1 schema from one schema document.
    public func compileSchema(_ document: SchemaDocument, baseURI: String? = nil) throws -> Schema {
        try compileSchema([document], baseURI: baseURI)
    }

    /// Compiles an XSD 1.1 schema from schema documents, with every
    /// document they include, import, redefine or override (the resolver
    /// is asked, kind `.schemaDocument`). Throws a `SchemaError` with every
    /// report when the schema has errors.
    /// - Parameter baseURI: against which relative URIs of documents given
    ///   by URI resolve.
    public func compileSchema(_ documents: [SchemaDocument], baseURI: String? = nil) throws -> Schema {
        try enter()
        var reports: [SchemaReport] = []
        do {
            let compiled = try core.calling { call in
                var elements: [sxml_schema_document] = []
                for document in documents {
                    var element = sxml_schema_document()
                    switch document {
                    case .text(let text, let uri):
                        element.document_source = SXML_SCHEMA_DOCUMENT_SOURCE_TEXT
                        element.document_text = call.arena.view(text)
                        element.document_uri = call.arena.view(uri ?? "")
                    case .bytes(let bytes, let uri):
                        element.document_source = SXML_SCHEMA_DOCUMENT_SOURCE_TEXT
                        element.document_text = call.arena.view(bytes)
                        element.document_uri = call.arena.view(uri ?? "")
                    case .resolved(let uri):
                        element.document_source = SXML_SCHEMA_DOCUMENT_SOURCE_RESOLVED
                        element.document_uri = call.arena.view(uri)
                    }
                    elements.append(element)
                }
                let sink = SchemaReports(core: core, isPrefixed: false)
                defer { reports = sink.reports }
                var configuration = sxml_schema_configuration()
                configuration.processor = core.processor
                configuration.schema_documents = sxml_schema_document_view(
                    schema_documents: call.arena.array(elements), schema_document_count: elements.count)
                configuration.base_uri = call.arena.view(baseURI ?? "")
                configuration.report_sink = sink.reportSink(call)
                configuration.error_record = call.record
                var made: OpaquePointer?
                let coreStatus = sxml_schema_create(core.allocator, &configuration, &made)
                if coreStatus != SXML_STATUS_OK {
                    sink.reportUnseenError(call.record)
                }
                try call.check(coreStatus)
                return made!
            }
            return Schema(processor: self, handle: compiled)
        } catch let error as SxmlError {
            throw SchemaError(error: error, reports: reports)
        }
    }
}

/// A schema report sink's Swift side: the reports of one call.
final class SchemaReports {
    unowned let core: CoreProcessor
    /// Whether a report's code carries its prefix (err:XTSE0010).
    let isPrefixed: Bool
    var reports: [SchemaReport] = []

    init(core: CoreProcessor, isPrefixed: Bool) {
        self.core = core
        self.isPrefixed = isPrefixed
    }

    func reportSink(_ call: CoreCall) -> sxml_schema_report_sink {
        sxml_schema_report_sink(state: call.state(self), operations: schemaReportSinkOperations)
    }

    func report(code: sxml_error_code, description: sxml_byte_view, location: sxml_source_location) -> SchemaReport {
        let localName = text(of: code.local_name)
        let prefix = isPrefixed ? text(of: code.namespace_prefix) : ""
        return SchemaReport(
            code: !prefix.isEmpty && !localName.isEmpty ? "\(prefix):\(localName)" : localName,
            description: text(of: description), sourceName: text(of: location.source_name),
            lineNumber: Int(location.line_number), columnNumber: Int(location.column_number))
    }

    /// Adds the error of a failed call as a report when the sink saw none.
    func reportUnseenError(_ record: UnsafePointer<sxml_error_record>) {
        if reports.isEmpty && record.pointee.code.local_name.byte_count != 0 {
            reports.append(
                report(
                    code: record.pointee.code, description: record.pointee.diagnostic.description,
                    location: record.pointee.diagnostic.location))
        }
    }
}

nonisolated(unsafe) let schemaReportSinkOperations = operationsTable(
    sxml_schema_report_sink_operations(receive: { state, report in
        let sink = Unmanaged<SchemaReports>.fromOpaque(state!).takeUnretainedValue()
        let report = report!.pointee
        return sink.core.callback {
            sink.reports.append(
                sink.report(code: report.code, description: report.description, location: report.location))
        }
    }))

/// A compiled XSD 1.1 schema (include/sxml/schema.h). It keeps its
/// processor alive.
public final class Schema {
    public let processor: Processor
    let handle: OpaquePointer

    init(processor: Processor, handle: OpaquePointer) {
        self.processor = processor
        self.handle = handle
    }

    deinit {
        sxml_schema_destroy(handle)
    }

    /// Validates XML text (XSD 1.1 Part 1, 5.2), parsed and validated in
    /// one pass so that reports have its lines and columns. An invalid
    /// document is not an error: see the result's validity and reports.
    /// Text that is not well-formed throws, as `Processor.parse` does.
    /// - Parameters:
    ///   - mode: `.strict`: the root needs a global declaration.
    ///   - type: validates the root against this type of the schema
    ///     instead, by NCName or Q{uri}local.
    ///   - uri: the document URI of the text, its reports' source name.
    public func validate(_ text: String, mode: ValidationMode = .strict, type: String? = nil,
                         uri: String? = nil) throws -> ValidationResult
    {
        try validateInput(node: nil, text: Array(text.utf8), mode: mode, type: type, uri: uri)
    }

    /// Validates an XML document in any encoding it declares.
    public func validate(_ bytes: [UInt8], mode: ValidationMode = .strict, type: String? = nil,
                         uri: String? = nil) throws -> ValidationResult
    {
        try validateInput(node: nil, text: bytes, mode: mode, type: type, uri: uri)
    }

    /// Validates a document or element node of this processor.
    public func validate(_ node: Value, mode: ValidationMode = .strict, type: String? = nil) throws
        -> ValidationResult
    {
        try processor.check(node)
        return try validateInput(node: node, text: [], mode: mode, type: type, uri: nil)
    }

    private func validateInput(node: Value?, text: [UInt8], mode: ValidationMode, type: String?,
                               uri: String?) throws -> ValidationResult
    {
        try processor.enter()
        let sink = SchemaReports(core: processor.core, isPrefixed: false)
        let (validity, document) = try withExtendedLifetime(node) {
            try processor.core.calling { call in
                try validate(call, node: node?.sequence, text: text, uri: uri ?? "", mode: mode, type: type, sink: sink)
            }
        }
        let validities: [Validity] = [.valid, .invalid, .notKnown]
        let index = Int(validity.rawValue)
        return ValidationResult(
            validity: index < validities.count ? validities[index] : .invalid, reports: sink.reports,
            document: document.map { processor.adopt($0) })
    }

    /// Validates node, or text when node is nil, in one call
    /// (sxml_schema_validate_node), which builds the validated document
    /// unless it is invalid.
    private func validate(_ call: CoreCall, node: sxml_sequence?, text: [UInt8], uri: String,
                          mode: ValidationMode, type: String?, sink: SchemaReports) throws
        -> (sxml_validity, sxml_sequence?)
    {
        let core = processor.core
        var request = sxml_schema_validation_request()
        request.validation_mode = sxml_validation_mode(rawValue: mode.rawValue)
        request.governing_type = sxml_builtin_type_identifier(SXML_TYPE_NONE)
        if let type {
            let name = try core.internName(call, type)
            if name.index != 0 && !sxml_schema_find_type(handle, name, &request.governing_type) {
                throw SxmlError(
                    status: .invalidArgument, codeNamespaceURI: "", codeLocalName: "", codePrefix: "",
                    description: "The schema has no type of that name", sourceName: "", lineNumber: 0,
                    columnNumber: 0)
            }
        }
        if let node {
            var reference = sxml_node_reference()
            var description = sxml_node_description()
            guard sxml_sequence_get_item(node, sxml_item_request(), &request.node) == SXML_STATUS_OK,
                sxml_item_get_node(request.node, &reference) == SXML_STATUS_OK,
                sxml_node_describe(reference, &description) == SXML_STATUS_OK,
                description.node_kind == SXML_NODE_KIND_DOCUMENT || description.node_kind == SXML_NODE_KIND_ELEMENT
            else {
                throw core.failure(SXML_STATUS_INVALID_ARGUMENT, record: nil)
            }
        }
        request.report_sink = sink.reportSink(call)
        request.error_record = call.record
        var outcome = sxml_validation_outcome()
        var root = sxml_item()
        var parse = sxml_xml_parse_request()
        let status = withUnsafeMutablePointer(to: &outcome) { outcomePointer -> sxml_status in
            request.outcome = outcomePointer
            if node != nil {
                return sxml_schema_validate_node(handle, &request, &root)
            }
            parse.input = call.arena.view(text)
            let uriView = call.arena.view(uri)
            parse.source_name = uriView
            parse.document_uri = uriView
            parse.base_uri = uriView
            parse.diagnostic = withUnsafeMutablePointer(to: &call.record.pointee.diagnostic) { $0 }
            return withUnsafePointer(to: &parse) { parsePointer in
                request.parse_request = parsePointer
                return sxml_schema_validate_node(handle, &request, &root)
            }
        }
        if status == SXML_STATUS_DYNAMIC_ERROR && outcome.validity == SXML_VALIDITY_INVALID {
            return (outcome.validity, nil)
        }
        try call.check(status)
        return (outcome.validity, sxml_sequence_from_item(root))
    }
}

@available(*, unavailable, message: "a processor is used by one thread at a time (D35)")
extension Schema: Sendable {}
