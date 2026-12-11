// Precompiled program containers (.sxmlc) and bytecode disassembly
// (include/sxml/program.h, docs/BYTECODE.md).
import Foundation
internal import CSxmlHost

/// Header metadata read from a precompiled `.sxmlc` container without loading it.
public struct ProgramInfo: Sendable, Equatable {
    public let language: ProgramLanguage
    public let codeFormat: ProgramCodeFormat
    public let formatVersion: UInt32
    public let requiredOptionalFeaturesMask: UInt32
    public let payloadByteCount: UInt32
    public let nativeTableFingerprint: UInt64
    public let featuresFingerprint: UInt64
}

/// Options for disassembling a compiled program's linear register bytecode.
public struct DisassembleOptions: Sendable, Equatable {
    public var format: ProgramDisassemblyFormat
    public var omitSourceLocations: Bool
    public var omitConstants: Bool
    public var functionIndex: UInt32

    public init(format: ProgramDisassemblyFormat = .text, omitSourceLocations: Bool = false,
                omitConstants: Bool = false, functionIndex: UInt32 = 0)
    {
        self.format = format
        self.omitSourceLocations = omitSourceLocations
        self.omitConstants = omitConstants
        self.functionIndex = functionIndex
    }
}

public struct ProgramDisassemblySource: Decodable, Sendable, Equatable {
    public let name: String
    public let line: Int
    public let column: Int
}

public struct ProgramDisassemblyConstant: Decodable, Sendable, Equatable {
    public let index: Int
    public let value: String
}

public struct ProgramDisassemblyGlobal: Decodable, Sendable, Equatable {
    public let index: Int
    public let namespace_uri: String
    public let local_name: String
    public let external: Bool
    public let stylesheet_parameter: Bool
    public let initializer_function: Int
}

public struct ProgramDisassemblyModule: Decodable, Sendable, Equatable {
    public let index: Int
    public let source_name: String
    public let static_base_uri: String
}

public struct ProgramDisassemblyInstruction: Decodable, Sendable, Equatable {
    public let pc: Int
    public let opcode: Int
    public let mnemonic: String
    public let flags: Int
    public let destination: Int
    public let operand: UInt32
    public let branch_target_pc: Int
    public let operands: String
    public let text: String
    public let source: ProgramDisassemblySource?
}

public struct ProgramDisassemblyFunction: Decodable, Sendable, Equatable {
    public let index: Int
    public let is_main: Bool
    public let namespace_uri: String
    public let local_name: String
    public let parameter_count: Int
    public let slot_count: Int
    public let entry_pc: Int
    public let first_pc: Int
    public let instruction_count: Int
    public let source: ProgramDisassemblySource?
    public let instructions: [ProgramDisassemblyInstruction]
}

/// Structured bytecode disassembly decoded from JSON disassembly output.
public struct ProgramDisassembly: Decodable, Sendable, Equatable {
    public let language: ProgramLanguage
    public let has_ir: Bool
    public let function_count: Int
    public let instruction_count: Int
    public let constant_count: Int
    public let global_count: Int
    public let module_count: Int
    public let span_count: Int
    public let constants: [ProgramDisassemblyConstant]
    public let globals: [ProgramDisassemblyGlobal]
    public let modules: [ProgramDisassemblyModule]
    public let functions: [ProgramDisassemblyFunction]
}

extension ProgramLanguage: Decodable {
    public init(from decoder: any Decoder) throws {
        let container = try decoder.singleValueContainer()
        let name = try container.decode(String.self)
        switch name {
        case "none": self = .none
        case "xpath": self = .xpath
        case "xquery": self = .xquery
        case "xslt": self = .xslt
        case "schematron": self = .schematron
        default:
            throw DecodingError.dataCorruptedError(
                in: container, debugDescription: "unknown program language: \(name)")
        }
    }
}

private final class StreamSinkState {
    let sink: ([UInt8]) throws -> Void
    var error: (any Error)?

    init(sink: @escaping ([UInt8]) throws -> Void) {
        self.sink = sink
    }
}

private func streamOutputCallback(_ rawState: UnsafeMutableRawPointer?,
                                  _ eventPointer: UnsafePointer<sxml_host_output_event>?) -> UInt32
{
    guard let rawState, let eventPointer else {
        return SXML_STATUS_INVALID_ARGUMENT.rawValue
    }
    let event = eventPointer.pointee
    if event.output_event_kind != SXML_HOST_OUTPUT_EVENT_KIND_BYTES.rawValue {
        return SXML_STATUS_OK.rawValue
    }
    let state = Unmanaged<StreamSinkState>.fromOpaque(rawState).takeUnretainedValue()
    let bytes: [UInt8]
    if let pointer = event.bytes.bytes, event.bytes.byte_count > 0 {
        bytes = Array(UnsafeBufferPointer(start: pointer, count: event.bytes.byte_count))
    } else {
        bytes = []
    }
    do {
        try state.sink(bytes)
        return SXML_STATUS_OK.rawValue
    } catch {
        state.error = error
        return SXML_STATUS_INPUT_OUTPUT_FAILED.rawValue
    }
}

extension Sxml {
    /// Validates a `.sxmlc` container header and CRC-32 checksum without needing a Processor.
    public static func inspectProgram(_ image: [UInt8]) throws -> ProgramInfo {
        var info = sxml_host_program_info(
            language: 0, code_format: 0, format_version: 0,
            required_optional_features_mask: 0, payload_byte_count: 0,
            native_table_fingerprint_low: 0, native_table_fingerprint_high: 0,
            features_fingerprint_low: 0, features_fingerprint_high: 0)
        let status: UInt32 = image.withUnsafeBufferPointer { buffer in
            var view = sxml_byte_view(bytes: buffer.baseAddress, byte_count: buffer.count)
            return sxml_host_program_inspect(&view, &info)
        }
        if status != SXML_STATUS_OK.rawValue {
            let cases = Status.allCases
            let mapped = Int(status) < cases.count ? cases[Int(status)] : .malformedInput
            throw SxmlError(
                status: mapped, codeNamespaceURI: "", codeLocalName: "", codePrefix: "",
                description: "invalid or unsupported .sxmlc program container",
                sourceName: "", lineNumber: 0, columnNumber: 0)
        }
        let languages = ProgramLanguage.allCases
        let formats = ProgramCodeFormat.allCases
        let language = Int(info.language) < languages.count ? languages[Int(info.language)] : .none
        let codeFormat = Int(info.code_format) < formats.count ? formats[Int(info.code_format)] : .none
        let nativeFingerprint =
            (UInt64(info.native_table_fingerprint_high) << 32) | UInt64(info.native_table_fingerprint_low)
        let featuresFingerprint =
            (UInt64(info.features_fingerprint_high) << 32) | UInt64(info.features_fingerprint_low)
        return ProgramInfo(
            language: language,
            codeFormat: codeFormat,
            formatVersion: info.format_version,
            requiredOptionalFeaturesMask: info.required_optional_features_mask,
            payloadByteCount: info.payload_byte_count,
            nativeTableFingerprint: nativeFingerprint,
            featuresFingerprint: featuresFingerprint)
    }
}

extension Processor {
    /// Validates a `.sxmlc` container header and CRC-32 checksum and returns its metadata.
    public func inspectProgram(_ image: [UInt8]) throws -> ProgramInfo {
        try Sxml.inspectProgram(image)
    }

    /// Loads a precompiled XPath 4.0 expression from a `.sxmlc` container image.
    public func loadExpression(_ image: [UInt8]) throws -> XPathExpression {
        try enter()
        let loaded: OpaquePointer? = image.withUnsafeBufferPointer { buffer in
            var view = sxml_byte_view(bytes: buffer.baseAddress, byte_count: buffer.count)
            return sxml_host_expression_load(handle, &view)
        }
        guard let expressionHandle = loaded else {
            throw failure()
        }
        var description = sxml_host_expression_description(variables: nil, variable_count: 0)
        sxml_host_expression_describe(expressionHandle, &description)
        var variables: [String] = []
        if let pointer = description.variables, description.variable_count > 0 {
            variables.reserveCapacity(description.variable_count)
            for index in 0..<description.variable_count {
                let entry = pointer[index]
                let uri = text(of: entry.namespace_uri)
                let local = text(of: entry.local_name)
                variables.append(uri.isEmpty ? local : "Q{\(uri)}\(local)")
            }
        }
        return XPathExpression(processor: self, handle: expressionHandle, variables: variables)
    }

    /// Loads a precompiled XQuery 4.0 main module from a `.sxmlc` container image.
    public func loadQuery(_ image: [UInt8]) throws -> XQuery {
        try enter()
        let loaded: OpaquePointer? = image.withUnsafeBufferPointer { buffer in
            var view = sxml_byte_view(bytes: buffer.baseAddress, byte_count: buffer.count)
            return sxml_host_query_load(handle, &view)
        }
        guard let queryHandle = loaded else {
            throw failure()
        }
        return XQuery(processor: self, handle: queryHandle)
    }

    /// Loads a precompiled XSLT 4.0 stylesheet from a `.sxmlc` container image.
    public func loadStylesheet(_ image: [UInt8]) throws -> Stylesheet {
        try enter()
        let loaded: OpaquePointer? = image.withUnsafeBufferPointer { buffer in
            var view = sxml_byte_view(bytes: buffer.baseAddress, byte_count: buffer.count)
            return sxml_host_stylesheet_load(handle, &view)
        }
        guard let stylesheetHandle = loaded else {
            throw failure()
        }
        return Stylesheet(processor: self, handle: stylesheetHandle)
    }

    /// Loads a precompiled ISO Schematron schema from a `.sxmlc` container image.
    public func loadSchematron(_ image: [UInt8]) throws -> Schematron {
        try enter()
        let loaded: OpaquePointer? = image.withUnsafeBufferPointer { buffer in
            var view = sxml_byte_view(bytes: buffer.baseAddress, byte_count: buffer.count)
            return sxml_host_schematron_load(handle, &view)
        }
        guard let schematronHandle = loaded else {
            throw failure()
        }
        return Schematron(processor: self, handle: schematronHandle)
    }

    func saveProgram(_ call: () -> UInt32) throws -> [UInt8] {
        try enter()
        if call() != SXML_STATUS_OK.rawValue {
            throw failure()
        }
        return outputBytes()
    }

    func streamProgram(chunkSize: Int, to sink: @escaping ([UInt8]) throws -> Void,
                       _ call: () -> UInt32) throws
    {
        try enter()
        let sinkState = StreamSinkState(sink: sink)
        let unmanaged = Unmanaged.passUnretained(sinkState)
        var configuration = sxml_host_output_configuration(
            writer: sxml_host_output_writer(
                state: unmanaged.toOpaque(), write: streamOutputCallback),
            chunk_byte_count: chunkSize > 0 ? UInt32(chunkSize) : 0)
        _ = sxml_host_set_output(handle, &configuration)
        defer {
            var reset = sxml_host_output_configuration(
                writer: sxml_host_output_writer(state: nil, write: nil),
                chunk_byte_count: 0)
            _ = sxml_host_set_output(handle, &reset)
        }
        let status = call()
        if let thrown = sinkState.error {
            throw thrown
        }
        if status != SXML_STATUS_OK.rawValue {
            throw failure()
        }
    }

    func disassembleProgram(options: DisassembleOptions,
                            _ call: (UnsafePointer<sxml_host_disassemble_request>) -> UInt32) throws
        -> String
    {
        try enter()
        var request = sxml_host_disassemble_request(
            format: options.format.rawValue,
            omit_source_locations: options.omitSourceLocations ? 1 : 0,
            omit_constants: options.omitConstants ? 1 : 0,
            function_index: options.functionIndex)
        if call(&request) != SXML_STATUS_OK.rawValue {
            throw failure()
        }
        return String(decoding: outputBytes(), as: UTF8.self)
    }

    func streamDisassembleProgram(options: DisassembleOptions, chunkSize: Int,
                                  to sink: @escaping ([UInt8]) throws -> Void,
                                  _ call: (UnsafePointer<sxml_host_disassemble_request>) -> UInt32)
        throws
    {
        var request = sxml_host_disassemble_request(
            format: options.format.rawValue,
            omit_source_locations: options.omitSourceLocations ? 1 : 0,
            omit_constants: options.omitConstants ? 1 : 0,
            function_index: options.functionIndex)
        try streamProgram(chunkSize: chunkSize, to: sink) {
            call(&request)
        }
    }

    func inspectBytecodeProgram(omitSourceLocations: Bool, omitConstants: Bool,
                                functionIndex: UInt32,
                                _ call: (UnsafePointer<sxml_host_disassemble_request>) -> UInt32)
        throws -> ProgramDisassembly
    {
        let json = try disassembleProgram(
            options: DisassembleOptions(
                format: .json, omitSourceLocations: omitSourceLocations,
                omitConstants: omitConstants, functionIndex: functionIndex),
            call)
        return try JSONDecoder().decode(ProgramDisassembly.self, from: Data(json.utf8))
    }
}

extension XPathExpression {
    /// Serializes this compiled XPath expression into a portable `.sxmlc` container.
    public func save() throws -> [UInt8] {
        try processor.saveProgram { sxml_host_expression_save(handle) }
    }

    /// Streams this compiled XPath expression's `.sxmlc` container bytes in chunks.
    public func save(chunkSize: Int = 0, to sink: @escaping ([UInt8]) throws -> Void) throws {
        try processor.streamProgram(chunkSize: chunkSize, to: sink) {
            sxml_host_expression_save(handle)
        }
    }

    /// Disassembles this expression's bytecode in text, JSON, or XML format.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions()) throws -> String {
        try processor.disassembleProgram(options: options) {
            sxml_host_expression_disassemble(handle, $0)
        }
    }

    /// Streams this expression's UTF-8 bytecode disassembly in chunks.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions(),
                            chunkSize: Int = 0,
                            to sink: @escaping ([UInt8]) throws -> Void) throws
    {
        try processor.streamDisassembleProgram(options: options, chunkSize: chunkSize, to: sink) {
            sxml_host_expression_disassemble(handle, $0)
        }
    }

    /// Returns the structured bytecode disassembly of this expression.
    public func inspectBytecode(omitSourceLocations: Bool = false, omitConstants: Bool = false,
                                functionIndex: UInt32 = 0) throws -> ProgramDisassembly
    {
        try processor.inspectBytecodeProgram(
            omitSourceLocations: omitSourceLocations, omitConstants: omitConstants,
            functionIndex: functionIndex) { sxml_host_expression_disassemble(handle, $0) }
    }
}

extension XQuery {
    /// Serializes this compiled XQuery module into a portable `.sxmlc` container.
    public func save() throws -> [UInt8] {
        try processor.saveProgram { sxml_host_query_save(handle) }
    }

    /// Streams this compiled XQuery module's `.sxmlc` container bytes in chunks.
    public func save(chunkSize: Int = 0, to sink: @escaping ([UInt8]) throws -> Void) throws {
        try processor.streamProgram(chunkSize: chunkSize, to: sink) {
            sxml_host_query_save(handle)
        }
    }

    /// Disassembles this query's bytecode in text, JSON, or XML format.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions()) throws -> String {
        try processor.disassembleProgram(options: options) {
            sxml_host_query_disassemble(handle, $0)
        }
    }

    /// Streams this query's UTF-8 bytecode disassembly in chunks.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions(),
                            chunkSize: Int = 0,
                            to sink: @escaping ([UInt8]) throws -> Void) throws
    {
        try processor.streamDisassembleProgram(options: options, chunkSize: chunkSize, to: sink) {
            sxml_host_query_disassemble(handle, $0)
        }
    }

    /// Returns the structured bytecode disassembly of this query.
    public func inspectBytecode(omitSourceLocations: Bool = false, omitConstants: Bool = false,
                                functionIndex: UInt32 = 0) throws -> ProgramDisassembly
    {
        try processor.inspectBytecodeProgram(
            omitSourceLocations: omitSourceLocations, omitConstants: omitConstants,
            functionIndex: functionIndex) { sxml_host_query_disassemble(handle, $0) }
    }
}

extension Stylesheet {
    /// Serializes this compiled XSLT stylesheet into a portable `.sxmlc` container.
    public func save() throws -> [UInt8] {
        try processor.saveProgram { sxml_host_stylesheet_save(handle) }
    }

    /// Streams this compiled XSLT stylesheet's `.sxmlc` container bytes in chunks.
    public func save(chunkSize: Int = 0, to sink: @escaping ([UInt8]) throws -> Void) throws {
        try processor.streamProgram(chunkSize: chunkSize, to: sink) {
            sxml_host_stylesheet_save(handle)
        }
    }

    /// Disassembles this stylesheet's bytecode in text, JSON, or XML format.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions()) throws -> String {
        try processor.disassembleProgram(options: options) {
            sxml_host_stylesheet_disassemble(handle, $0)
        }
    }

    /// Streams this stylesheet's UTF-8 bytecode disassembly in chunks.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions(),
                            chunkSize: Int = 0,
                            to sink: @escaping ([UInt8]) throws -> Void) throws
    {
        try processor.streamDisassembleProgram(options: options, chunkSize: chunkSize, to: sink) {
            sxml_host_stylesheet_disassemble(handle, $0)
        }
    }

    /// Returns the structured bytecode disassembly of this stylesheet.
    public func inspectBytecode(omitSourceLocations: Bool = false, omitConstants: Bool = false,
                                functionIndex: UInt32 = 0) throws -> ProgramDisassembly
    {
        try processor.inspectBytecodeProgram(
            omitSourceLocations: omitSourceLocations, omitConstants: omitConstants,
            functionIndex: functionIndex) { sxml_host_stylesheet_disassemble(handle, $0) }
    }
}

extension Schematron {
    /// Serializes this compiled Schematron schema into a portable `.sxmlc` container.
    public func save() throws -> [UInt8] {
        try processor.saveProgram { sxml_host_schematron_save(handle) }
    }

    /// Streams this compiled Schematron schema's `.sxmlc` container bytes in chunks.
    public func save(chunkSize: Int = 0, to sink: @escaping ([UInt8]) throws -> Void) throws {
        try processor.streamProgram(chunkSize: chunkSize, to: sink) {
            sxml_host_schematron_save(handle)
        }
    }

    /// Disassembles this Schematron schema's bytecode in text, JSON, or XML format.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions()) throws -> String {
        try processor.disassembleProgram(options: options) {
            sxml_host_schematron_disassemble(handle, $0)
        }
    }

    /// Streams this Schematron schema's UTF-8 bytecode disassembly in chunks.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions(),
                            chunkSize: Int = 0,
                            to sink: @escaping ([UInt8]) throws -> Void) throws
    {
        try processor.streamDisassembleProgram(options: options, chunkSize: chunkSize, to: sink) {
            sxml_host_schematron_disassemble(handle, $0)
        }
    }

    /// Returns the structured bytecode disassembly of this Schematron schema.
    public func inspectBytecode(omitSourceLocations: Bool = false, omitConstants: Bool = false,
                                functionIndex: UInt32 = 0) throws -> ProgramDisassembly
    {
        try processor.inspectBytecodeProgram(
            omitSourceLocations: omitSourceLocations, omitConstants: omitConstants,
            functionIndex: functionIndex) { sxml_host_schematron_disassemble(handle, $0) }
    }
}
