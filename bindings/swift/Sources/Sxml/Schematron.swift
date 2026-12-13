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
        guard let schematronHandle = sxml_host_schematron_create(handle) else {
            throw failure()
        }
        var compiled = false
        defer {
            if !compiled {
                sxml_host_schematron_destroy(schematronHandle)
            }
        }
        var scratch = Scratch(processor: handle)
        defer { scratch.release() }
        let hostParams: [sxml_host_schematron_parameter] = try parameters.map { name, value in
            sxml_host_schematron_parameter(
                name: try scratch.view(name),
                value: try scratch.view(value))
        }
        let paramsPointer = try scratch.array(hostParams)
        let textView: sxml_byte_view =
            if let text {
                try scratch.view(text)
            } else {
                sxml_byte_view(bytes: nil, byte_count: 0)
            }
        var request = sxml_host_schematron_compile_request(
            text: textView,
            uri: try scratch.view(optional: uri),
            base_uri: try scratch.view(optional: baseURI),
            phase: try scratch.view(optional: phase),
            parameters: paramsPointer,
            parameter_count: hostParams.count,
            side_results: noSideResults)
        let status = sxml_host_schematron_compile(schematronHandle, &request)
        let allReports = schemaReports(sideResults(request.side_results))
        // A compatibility report is a warning, kept with the schema.
        let warnings = allReports.filter { $0.code == "schematron:compatibility" }
        let reports = allReports.filter { $0.code != "schematron:compatibility" }
        if status != SXML_STATUS_OK.rawValue {
            let error = failure()
            if !reports.isEmpty, let sxmlError = error as? SxmlError {
                throw SchemaError(error: sxmlError, reports: reports)
            }
            throw error
        }
        compiled = true
        return Schematron(processor: self, handle: schematronHandle, warnings: warnings)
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
        var desc = sxml_host_schematron_description(
            title: sxml_byte_view(bytes: nil, byte_count: 0),
            schema_version: sxml_byte_view(bytes: nil, byte_count: 0),
            schematron_edition: sxml_byte_view(bytes: nil, byte_count: 0),
            query_binding: sxml_byte_view(bytes: nil, byte_count: 0),
            phase: sxml_byte_view(bytes: nil, byte_count: 0))
        sxml_host_schematron_describe(handle, &desc)
        self.title = text(of: desc.title)
        self.schemaVersion = text(of: desc.schema_version)
        self.schematronEdition = text(of: desc.schematron_edition)
        self.queryBinding = text(of: desc.query_binding)
        self.phase = text(of: desc.phase)
    }

    deinit {
        sxml_host_schematron_destroy(handle)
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
        var scratch = Scratch(processor: processor.handle)
        defer { scratch.release() }
        var request = sxml_host_schematron_validate_request(
            node: node?.handle,
            text: node == nil ? try scratch.view(text) : sxml_byte_view(bytes: nil, byte_count: 0),
            document_uri: try scratch.view(optional: uri),
            reports_fired_rules: firedRules ? 1 : 0,
            writes_svrl: svrl ? 1 : 0)
        let status = withExtendedLifetime(node) {
            sxml_host_schematron_validate(handle, &request)
        }
        if status != SXML_STATUS_OK.rawValue {
            throw processor.failure()
        }
        let jsonBytes = processor.outputBytes()
        return try JSONDecoder().decode(SchematronResult.self, from: Data(jsonBytes))
    }
}

@available(*, unavailable, message: "a processor is used by one thread at a time (D35)")
extension Schematron: Sendable {}
