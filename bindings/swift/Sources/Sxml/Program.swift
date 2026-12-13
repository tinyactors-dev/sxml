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

extension Sxml {
    /// Reads a .sxmlc image's container header (include/sxml/program.h,
    /// "sxml_program_image_inspect") without loading it.
    public static func inspectProgram(_ image: [UInt8]) throws -> ProgramInfo {
        var info = sxml_program_header_info()
        let coreStatus = image.withUnsafeBufferPointer { buffer in
            sxml_program_image_inspect(sxml_byte_view(bytes: buffer.baseAddress, byte_count: buffer.count), &info)
        }
        if coreStatus != SXML_STATUS_OK {
            throw SxmlError(
                status: Status(core: coreStatus), codeNamespaceURI: "", codeLocalName: "", codePrefix: "",
                description: "invalid or unsupported .sxmlc program container",
                sourceName: "", lineNumber: 0, columnNumber: 0)
        }
        let languages = ProgramLanguage.allCases
        let formats = ProgramCodeFormat.allCases
        let languageIndex = Int(info.language.rawValue)
        let formatIndex = Int(info.code_format.rawValue)
        return ProgramInfo(
            language: languageIndex < languages.count ? languages[languageIndex] : .none,
            codeFormat: formatIndex < formats.count ? formats[formatIndex] : .none,
            formatVersion: UInt32(info.format_version),
            requiredOptionalFeaturesMask: info.required_optional_features_mask,
            payloadByteCount: info.payload_byte_count,
            nativeTableFingerprint: info.native_table_fingerprint,
            featuresFingerprint: info.features_fingerprint)
    }
}

extension Processor {
    /// Reads a .sxmlc image's container header, as `Sxml.inspectProgram`.
    public func inspectProgram(_ image: [UInt8]) throws -> ProgramInfo {
        try Sxml.inspectProgram(image)
    }

    /// Loads a compiled XPath expression from its .sxmlc image.
    public func loadExpression(_ image: [UInt8]) throws -> XPathExpression {
        try enter()
        return try core.calling { call in
            var loaded: OpaquePointer?
            var request = loadRequest(call, image)
            try call.check(sxml_xpath_expression_load(core.allocator, &request, &loaded))
            return try expressionOf(call, loaded!)
        }
    }

    /// An expression over loaded, with the names of its variables;
    /// destroys loaded when it cannot read them.
    func expressionOf(_ call: CoreCall, _ expression: OpaquePointer) throws -> XPathExpression {
        do {
            var names: [sxml_name_identifier] = []
            var variables: [String] = []
            for index in 0..<sxml_xpath_expression_variable_count(expression) {
                var declaration = sxml_variable_declaration()
                try call.check(sxml_xpath_expression_get_variable(expression, index, &declaration))
                names.append(declaration.variable_name)
                variables.append(try core.nameText(call, declaration.variable_name))
            }
            return XPathExpression(processor: self, handle: expression, names: names, variables: variables)
        } catch {
            sxml_xpath_expression_destroy(expression)
            throw error
        }
    }

    /// Loads a compiled XQuery main module from its .sxmlc image.
    public func loadQuery(_ image: [UInt8]) throws -> XQuery {
        try enter()
        return XQuery(processor: self, handle: try core.calling { call in
            var loaded: OpaquePointer?
            var request = loadRequest(call, image)
            try call.check(sxml_xquery_query_load(core.allocator, &request, &loaded))
            return loaded!
        })
    }

    /// Loads a compiled XSLT stylesheet from its .sxmlc image.
    public func loadStylesheet(_ image: [UInt8]) throws -> Stylesheet {
        try enter()
        return Stylesheet(processor: self, handle: try core.calling { call in
            var loaded: OpaquePointer?
            var request = loadRequest(call, image)
            try call.check(sxml_xslt_stylesheet_load(core.allocator, &request, &loaded))
            return loaded!
        })
    }

    /// Loads a compiled Schematron schema from its .sxmlc image.
    public func loadSchematron(_ image: [UInt8]) throws -> Schematron {
        try enter()
        return Schematron(processor: self, handle: try core.calling { call in
            var loaded: OpaquePointer?
            var request = loadRequest(call, image)
            try call.check(sxml_schematron_load(core.allocator, &request, &loaded))
            return loaded!
        })
    }

    private func loadRequest(_ call: CoreCall, _ image: [UInt8]) -> sxml_program_load_request {
        sxml_program_load_request(
            processor: core.processor, image_bytes: call.arena.view(image),
            diagnostic: withUnsafeMutablePointer(to: &call.record.pointee.diagnostic) { $0 })
    }

    /// Runs write with an output stream: the processor's buffer, whose
    /// bytes it returns, or sink's chunks of chunkSize (0: 65,536) bytes.
    private func programOutput(chunkSize: Int, sink: (([UInt8]) throws -> Void)?,
                               _ write: (sxml_output_stream) -> sxml_status) throws -> [UInt8]
    {
        try enter()
        let output = sink.map {
            ChunkedOutput(OutputRouter(ChunkSink($0)), capacity: chunkSize > 0 ? chunkSize : 65536)
        }
        return try core.calling { call in
            try core.writing(call, output, write)
        }
    }

    func saveProgram(_ save: (sxml_output_stream) -> sxml_status) throws -> [UInt8] {
        try programOutput(chunkSize: 0, sink: nil, save)
    }

    func streamProgram(chunkSize: Int, to sink: @escaping ([UInt8]) throws -> Void,
                       _ save: (sxml_output_stream) -> sxml_status) throws
    {
        _ = try programOutput(chunkSize: chunkSize, sink: sink, save)
    }

    private func disassembling(_ options: DisassembleOptions, _ view: sxml_program_view)
        -> (sxml_output_stream) -> sxml_status
    {
        { stream in
            var coreOptions = sxml_program_disassembly_options(
                format: sxml_program_disassembly_format(rawValue: options.format.rawValue),
                omit_source_locations: options.omitSourceLocations,
                omit_constants: options.omitConstants,
                function_index: options.functionIndex)
            return sxml_program_disassemble(view, &coreOptions, stream)
        }
    }

    func disassembleProgram(options: DisassembleOptions, _ view: () -> sxml_program_view) throws
        -> String
    {
        String(decoding: try programOutput(chunkSize: 0, sink: nil, disassembling(options, view())), as: UTF8.self)
    }

    func streamDisassembleProgram(options: DisassembleOptions, chunkSize: Int,
                                  to sink: @escaping ([UInt8]) throws -> Void,
                                  _ view: () -> sxml_program_view) throws
    {
        _ = try programOutput(chunkSize: chunkSize, sink: sink, disassembling(options, view()))
    }

    func inspectBytecodeProgram(omitSourceLocations: Bool, omitConstants: Bool,
                                functionIndex: UInt32, _ view: () -> sxml_program_view)
        throws -> ProgramDisassembly
    {
        let json = try disassembleProgram(
            options: DisassembleOptions(
                format: .json, omitSourceLocations: omitSourceLocations,
                omitConstants: omitConstants, functionIndex: functionIndex),
            view)
        return try JSONDecoder().decode(ProgramDisassembly.self, from: Data(json.utf8))
    }
}

extension XPathExpression {
    /// Serializes this compiled XPath expression into a portable `.sxmlc` container.
    public func save() throws -> [UInt8] {
        try processor.saveProgram { sxml_xpath_expression_save(handle, $0) }
    }

    /// Streams this compiled XPath expression's `.sxmlc` container bytes in chunks.
    public func save(chunkSize: Int = 0, to sink: @escaping ([UInt8]) throws -> Void) throws {
        try processor.streamProgram(chunkSize: chunkSize, to: sink) {
            sxml_xpath_expression_save(handle, $0)
        }
    }

    /// Disassembles this expression's bytecode in text, JSON, or XML format.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions()) throws -> String {
        try processor.disassembleProgram(options: options) {
            sxml_xpath_expression_program(handle)
        }
    }

    /// Streams this expression's UTF-8 bytecode disassembly in chunks.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions(),
                            chunkSize: Int = 0,
                            to sink: @escaping ([UInt8]) throws -> Void) throws
    {
        try processor.streamDisassembleProgram(options: options, chunkSize: chunkSize, to: sink) {
            sxml_xpath_expression_program(handle)
        }
    }

    /// Returns the structured bytecode disassembly of this expression.
    public func inspectBytecode(omitSourceLocations: Bool = false, omitConstants: Bool = false,
                                functionIndex: UInt32 = 0) throws -> ProgramDisassembly
    {
        try processor.inspectBytecodeProgram(
            omitSourceLocations: omitSourceLocations, omitConstants: omitConstants,
            functionIndex: functionIndex) { sxml_xpath_expression_program(handle) }
    }
}

extension XQuery {
    /// Serializes this compiled XQuery module into a portable `.sxmlc` container.
    public func save() throws -> [UInt8] {
        try processor.saveProgram { sxml_xquery_query_save(handle, $0) }
    }

    /// Streams this compiled XQuery module's `.sxmlc` container bytes in chunks.
    public func save(chunkSize: Int = 0, to sink: @escaping ([UInt8]) throws -> Void) throws {
        try processor.streamProgram(chunkSize: chunkSize, to: sink) {
            sxml_xquery_query_save(handle, $0)
        }
    }

    /// Disassembles this query's bytecode in text, JSON, or XML format.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions()) throws -> String {
        try processor.disassembleProgram(options: options) {
            sxml_xquery_query_program(handle)
        }
    }

    /// Streams this query's UTF-8 bytecode disassembly in chunks.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions(),
                            chunkSize: Int = 0,
                            to sink: @escaping ([UInt8]) throws -> Void) throws
    {
        try processor.streamDisassembleProgram(options: options, chunkSize: chunkSize, to: sink) {
            sxml_xquery_query_program(handle)
        }
    }

    /// Returns the structured bytecode disassembly of this query.
    public func inspectBytecode(omitSourceLocations: Bool = false, omitConstants: Bool = false,
                                functionIndex: UInt32 = 0) throws -> ProgramDisassembly
    {
        try processor.inspectBytecodeProgram(
            omitSourceLocations: omitSourceLocations, omitConstants: omitConstants,
            functionIndex: functionIndex) { sxml_xquery_query_program(handle) }
    }
}

extension Stylesheet {
    /// Serializes this compiled XSLT stylesheet into a portable `.sxmlc` container.
    public func save() throws -> [UInt8] {
        try processor.saveProgram { sxml_xslt_stylesheet_save(handle, $0) }
    }

    /// Streams this compiled XSLT stylesheet's `.sxmlc` container bytes in chunks.
    public func save(chunkSize: Int = 0, to sink: @escaping ([UInt8]) throws -> Void) throws {
        try processor.streamProgram(chunkSize: chunkSize, to: sink) {
            sxml_xslt_stylesheet_save(handle, $0)
        }
    }

    /// Disassembles this stylesheet's bytecode in text, JSON, or XML format.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions()) throws -> String {
        try processor.disassembleProgram(options: options) {
            sxml_xslt_stylesheet_program(handle)
        }
    }

    /// Streams this stylesheet's UTF-8 bytecode disassembly in chunks.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions(),
                            chunkSize: Int = 0,
                            to sink: @escaping ([UInt8]) throws -> Void) throws
    {
        try processor.streamDisassembleProgram(options: options, chunkSize: chunkSize, to: sink) {
            sxml_xslt_stylesheet_program(handle)
        }
    }

    /// Returns the structured bytecode disassembly of this stylesheet.
    public func inspectBytecode(omitSourceLocations: Bool = false, omitConstants: Bool = false,
                                functionIndex: UInt32 = 0) throws -> ProgramDisassembly
    {
        try processor.inspectBytecodeProgram(
            omitSourceLocations: omitSourceLocations, omitConstants: omitConstants,
            functionIndex: functionIndex) { sxml_xslt_stylesheet_program(handle) }
    }
}

extension Schematron {
    /// Serializes this compiled Schematron schema into a portable `.sxmlc` container.
    public func save() throws -> [UInt8] {
        try processor.saveProgram { sxml_schematron_save(handle, $0) }
    }

    /// Streams this compiled Schematron schema's `.sxmlc` container bytes in chunks.
    public func save(chunkSize: Int = 0, to sink: @escaping ([UInt8]) throws -> Void) throws {
        try processor.streamProgram(chunkSize: chunkSize, to: sink) {
            sxml_schematron_save(handle, $0)
        }
    }

    /// Disassembles this Schematron schema's bytecode in text, JSON, or XML format.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions()) throws -> String {
        try processor.disassembleProgram(options: options) {
            sxml_schematron_program(handle)
        }
    }

    /// Streams this Schematron schema's UTF-8 bytecode disassembly in chunks.
    public func disassemble(_ options: DisassembleOptions = DisassembleOptions(),
                            chunkSize: Int = 0,
                            to sink: @escaping ([UInt8]) throws -> Void) throws
    {
        try processor.streamDisassembleProgram(options: options, chunkSize: chunkSize, to: sink) {
            sxml_schematron_program(handle)
        }
    }

    /// Returns the structured bytecode disassembly of this Schematron schema.
    public func inspectBytecode(omitSourceLocations: Bool = false, omitConstants: Bool = false,
                                functionIndex: UInt32 = 0) throws -> ProgramDisassembly
    {
        try processor.inspectBytecodeProgram(
            omitSourceLocations: omitSourceLocations, omitConstants: omitConstants,
            functionIndex: functionIndex) { sxml_schematron_program(handle) }
    }
}
