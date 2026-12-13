// ISO Schematron 2025 validation (include/sxml/schematron.h, D323).
import Foundation
internal import CSxmlHost

/// A diagnostic evaluated for a Schematron finding.
public struct SchematronDiagnostic: Decodable, Sendable, Equatable {
    public let id: String
    public let language: String
    public let text: String
}

/// A property evaluated for a Schematron finding.
public struct SchematronProperty: Decodable, Sendable, Equatable {
    public let id: String
    public let role: String
    public let scheme: String
    public let text: String
}

/// A failed assert, successful report, or (when requested) fired rule.
public struct SchematronFinding: Decodable, Sendable, Equatable {
    public let kind: String
    public let id: String
    public let role: String
    public let flag: String
    public let severity: String
    public let isError: Bool
    public let message: String
    public let diagnostics: [SchematronDiagnostic]
    public let properties: [SchematronProperty]
    public let patternId: String
    public let test: String
    public let path: String
    public let sourceName: String
    public let document: String
    public let lineNumber: Int
    public let columnNumber: Int
    public let schemaSourceName: String
    public let schemaLineNumber: Int
    public let schemaColumnNumber: Int
}

/// What a Schematron validation found.
public struct SchematronResult: Decodable, Sendable, Equatable {
    public let valid: Bool
    public let phase: String
    public let findings: [SchematronFinding]
    public let svrl: String?
}

extension Processor {
    /// Compiles an ISO Schematron schema from its XML text.
    public func compileSchematron(_ text: String, uri: String? = nil, phase: String? = nil,
                                  baseURI: String? = nil,
                                  parameters: [String: String] = [:]) throws -> Schematron
    {
        try compileSchematronInput(text: Array(text.utf8), uri: uri, phase: phase,
                                   baseURI: baseURI, parameters: parameters)
    }

    /// Compiles an ISO Schematron schema from raw bytes in any encoding it declares.
    public func compileSchematron(_ bytes: [UInt8], uri: String? = nil, phase: String? = nil,
                                  baseURI: String? = nil,
                                  parameters: [String: String] = [:]) throws -> Schematron
    {
        try compileSchematronInput(text: bytes, uri: uri, phase: phase,
                                   baseURI: baseURI, parameters: parameters)
    }

    /// Compiles an ISO Schematron schema resolved by URI through the processor's resolver.
    public func compileSchematron(resolvedURI uri: String, phase: String? = nil,
                                  baseURI: String? = nil,
                                  parameters: [String: String] = [:]) throws -> Schematron
    {
        try compileSchematronInput(text: nil, uri: uri, phase: phase,
                                   baseURI: baseURI, parameters: parameters)
    }

    private func compileSchematronInput(text: [UInt8]?, uri: String?, phase: String?,
                                        baseURI: String?, parameters: [String: String]) throws
        -> Schematron
    {
        try enter()
        let sink = SchemaReports(core: core, isPrefixed: true)
        let compiled = Result {
            try core.calling { call in
                let elements = parameters.sorted(by: { $0.key < $1.key }).map { name, value in
                    sxml_schematron_parameter(name: call.arena.view(name), value: call.arena.view(value))
                }
                var configuration = sxml_schematron_configuration()
                configuration.processor = core.processor
                if let text {
                    configuration.document_source = SXML_SCHEMATRON_DOCUMENT_SOURCE_TEXT
                    configuration.document_text = call.arena.view(text)
                } else {
                    configuration.document_source = SXML_SCHEMATRON_DOCUMENT_SOURCE_RESOLVED
                }
                configuration.document_uri = call.arena.view(uri ?? "")
                configuration.base_uri = call.arena.view(baseURI ?? "")
                configuration.phase_id = call.arena.view(phase ?? "")
                configuration.parameters = sxml_schematron_parameter_view(
                    parameters: call.arena.array(elements), parameter_count: elements.count)
                configuration.report_sink = sink.reportSink(call)
                configuration.error_record = call.record
                var made: OpaquePointer?
                try call.check(sxml_schematron_create(core.allocator, &configuration, &made))
                return made!
            }
        }
        // A compatibility report is a warning, kept with the schema.
        let warnings = sink.reports.filter { $0.code == "schematron:compatibility" }
        let reports = sink.reports.filter { $0.code != "schematron:compatibility" }
        switch compiled {
        case .success(let schematronHandle):
            return Schematron(processor: self, handle: schematronHandle, warnings: warnings)
        case .failure(let error as SxmlError) where !reports.isEmpty:
            throw SchemaError(error: error, reports: reports)
        case .failure(let error):
            throw error
        }
    }
}

/// A compiled ISO Schematron schema, validated against many documents.
public final class Schematron {
    public let processor: Processor
    let handle: OpaquePointer

    /// Metadata describing the compiled schema.
    public let title: String
    public let schemaVersion: String
    public let schematronEdition: String
    public let queryBinding: String
    public let phase: String
    /// The schema's warnings (code "schematron:compatibility"): a
    /// parameter named twice in one pattern instance, a pattern's let read
    /// by another pattern, a rule's let after its assertions. Read as their
    /// authors mean them; each names the clause it deviates from.
    public let warnings: [SchemaReport]

    init(processor: Processor, handle: OpaquePointer, warnings: [SchemaReport] = []) {
        self.processor = processor
        self.handle = handle
        self.warnings = warnings
        var desc = sxml_schematron_description()
        sxml_schematron_describe(handle, &desc)
        self.title = text(of: desc.title)
        self.schemaVersion = text(of: desc.schema_version)
        self.schematronEdition = text(of: desc.schematron_edition)
        self.queryBinding = text(of: desc.query_binding)
        self.phase = text(of: desc.phase_id)
    }

    deinit {
        sxml_schematron_destroy(handle)
    }

    /// Validates an XML string with the compiled Schematron schema.
    public func validate(_ text: String, uri: String? = nil, firedRules: Bool = false,
                         svrl: Bool = false) throws -> SchematronResult
    {
        try validateInput(node: nil, text: Array(text.utf8), uri: uri, firedRules: firedRules, svrl: svrl)
    }

    /// Validates XML bytes in any encoding they declare.
    public func validate(_ bytes: [UInt8], uri: String? = nil, firedRules: Bool = false,
                         svrl: Bool = false) throws -> SchematronResult
    {
        try validateInput(node: nil, text: bytes, uri: uri, firedRules: firedRules, svrl: svrl)
    }

    /// Validates a document or element node of this processor.
    public func validate(_ node: Value, firedRules: Bool = false, svrl: Bool = false) throws
        -> SchematronResult
    {
        try processor.check(node)
        return try validateInput(node: node, text: [], uri: nil, firedRules: firedRules, svrl: svrl)
    }

    private func validateInput(node: Value?, text: [UInt8], uri: String?, firedRules: Bool,
                               svrl: Bool) throws -> SchematronResult
    {
        try processor.enter()
        let core = processor.core
        let findings = SchematronFindings(core: core)
        return try withExtendedLifetime(node) {
            try core.calling { call in
                var item = sxml_item()
                if let node {
                    try call.check(sxml_sequence_get_item(node.sequence, sxml_item_request(), &item))
                } else {
                    var request = sxml_xml_parse_request()
                    request.input = call.arena.view(text)
                    let uriView = call.arena.view(uri ?? "")
                    request.source_name = uriView
                    request.document_uri = uriView
                    request.base_uri = uriView
                    request.diagnostic = withUnsafeMutablePointer(to: &call.record.pointee.diagnostic) { $0 }
                    try call.check(sxml_processor_parse_document(core.processor, &request, &item))
                }
                defer {
                    if node == nil {
                        sxml_item_release(item)
                    }
                }
                var svrlBytes: [UInt8] = []
                var request = sxml_schematron_validation_request()
                request.node = item
                request.report_sink = sxml_schematron_report_sink(
                    state: call.state(findings), operations: schematronReportSinkOperations)
                if svrl {
                    request.svrl_output_stream = core.stream(call) { svrlBytes.append(contentsOf: $0) }
                }
                request.error_record = call.record
                request.reports_fired_rules = firedRules
                var outcome = sxml_schematron_outcome()
                try call.check(sxml_schematron_validate_node(handle, &request, &outcome))
                return SchematronResult(
                    valid: outcome.error_finding_count == 0, phase: String(decoding: bytes(of: outcome.phase_id), as: UTF8.self),
                    findings: findings.findings, svrl: svrl ? String(decoding: svrlBytes, as: UTF8.self) : nil)
            }
        }
    }
}

/// A Schematron report sink's Swift side: the findings of one validation.
final class SchematronFindings {
    unowned let core: CoreProcessor
    var findings: [SchematronFinding] = []

    init(core: CoreProcessor) {
        self.core = core
    }
}

private let findingKinds = ["failed-assert", "successful-report", "fired-rule"]

nonisolated(unsafe) let schematronReportSinkOperations = operationsTable(
    sxml_schematron_report_sink_operations(receive: { state, report in
        let sink = Unmanaged<SchematronFindings>.fromOpaque(state!).takeUnretainedValue()
        let report = report!.pointee
        return sink.core.callback {
            let diagnostics = (0..<report.diagnostics.diagnostic_count).map { index in
                let diagnostic = report.diagnostics.diagnostics[index]
                return SchematronDiagnostic(
                    id: text(of: diagnostic.diagnostic_id), language: text(of: diagnostic.language),
                    text: text(of: diagnostic.text))
            }
            let properties = (0..<report.properties.property_count).map { index in
                let property = report.properties.properties[index]
                return SchematronProperty(
                    id: text(of: property.property_id), role: text(of: property.role),
                    scheme: text(of: property.scheme), text: text(of: property.text))
            }
            sink.findings.append(
                SchematronFinding(
                    kind: findingKinds[Int(report.report_kind.rawValue % 3)], id: text(of: report.id),
                    role: text(of: report.role), flag: text(of: report.flag),
                    severity: text(of: report.severity), isError: report.is_error,
                    message: text(of: report.message), diagnostics: diagnostics, properties: properties,
                    patternId: text(of: report.pattern_id), test: text(of: report.test_text),
                    path: text(of: report.node_path), sourceName: text(of: report.node_location.source_name),
                    document: text(of: report.document_uri),
                    lineNumber: Int(report.node_location.line_number),
                    columnNumber: Int(report.node_location.column_number),
                    schemaSourceName: text(of: report.schema_location.source_name),
                    schemaLineNumber: Int(report.schema_location.line_number),
                    schemaColumnNumber: Int(report.schema_location.column_number)))
        }
    }))

@available(*, unavailable, message: "a processor is used by one thread at a time (D35)")
extension Schematron: Sendable {}
