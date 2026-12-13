// EXI 1.0 encoding and decoding (include/sxml/exi.h, D333).
internal import CSxmlHost

/// Fidelity options preserved in an EXI 1.0 stream (EXI 1.0, 6.3).
public struct ExiPreserve: OptionSet, Sendable, Hashable {
    public let rawValue: UInt32

    public init(rawValue: UInt32) {
        self.rawValue = rawValue
    }

    public static let comments = ExiPreserve(rawValue: 1 << 0)
    public static let processingInstructions = ExiPreserve(rawValue: 1 << 1)
    public static let dtd = ExiPreserve(rawValue: 1 << 2)
    public static let prefixes = ExiPreserve(rawValue: 1 << 3)
    public static let lexicalValues = ExiPreserve(rawValue: 1 << 4)
}

/// Options for `Processor.encodeExi` and `Processor.parseExi` (EXI 1.0, 5.4).
public struct ExiOptions {
    public var alignment: ExiAlignment
    public var preserve: ExiPreserve
    public var fragment: Bool
    public var strict: Bool
    public var selfContained: Bool
    public var blockSize: UInt32?
    public var valueMaxLength: UInt32?
    public var valuePartitionCapacity: UInt32?
    public var includeCookie: Bool
    public var includeOptions: Bool
    public var canonical: Bool
    public var includeSchemaId: Bool
    public var omitOptionsDocument: Bool
    public var utcTime: Bool
    public var selfContainedElements: [String]
    public var schema: Schema?

    public init(
        alignment: ExiAlignment = .bitPacked,
        preserve: ExiPreserve = [],
        fragment: Bool = false,
        strict: Bool = false,
        selfContained: Bool = false,
        blockSize: UInt32? = nil,
        valueMaxLength: UInt32? = nil,
        valuePartitionCapacity: UInt32? = nil,
        includeCookie: Bool = false,
        includeOptions: Bool = false,
        canonical: Bool = false,
        includeSchemaId: Bool = false,
        omitOptionsDocument: Bool = false,
        utcTime: Bool = false,
        selfContainedElements: [String] = [],
        schema: Schema? = nil
    ) {
        self.alignment = alignment
        self.preserve = preserve
        self.fragment = fragment
        self.strict = strict
        self.selfContained = selfContained
        self.blockSize = blockSize
        self.valueMaxLength = valueMaxLength
        self.valuePartitionCapacity = valuePartitionCapacity
        self.includeCookie = includeCookie
        self.includeOptions = includeOptions
        self.canonical = canonical
        self.includeSchemaId = includeSchemaId
        self.omitOptionsDocument = omitOptionsDocument
        self.utcTime = utcTime
        self.selfContainedElements = selfContainedElements
        self.schema = schema
    }

    /// The options as core reads them; throws when the schema belongs to
    /// another processor.
    func coreOptions(for processor: Processor) throws -> sxml_exi_options {
        if let schema, schema.processor !== processor {
            throw SxmlUsageError.valueOfAnotherProcessor
        }
        var options = sxml_exi_options()
        options.alignment = sxml_exi_alignment(rawValue: alignment.rawValue)
        options.fidelity = sxml_exi_fidelity(
            preserves_comments: preserve.contains(.comments),
            preserves_processing_instructions: preserve.contains(.processingInstructions),
            preserves_dtd: preserve.contains(.dtd),
            preserves_prefixes: preserve.contains(.prefixes),
            preserves_lexical_values: preserve.contains(.lexicalValues))
        options.is_fragment = fragment
        options.is_strict = strict
        options.allows_self_contained = selfContained
        options.has_block_size = blockSize != nil
        options.block_size = blockSize ?? 0
        options.has_value_max_length = valueMaxLength != nil
        options.value_max_length = valueMaxLength ?? 0
        options.has_value_partition_capacity = valuePartitionCapacity != nil
        options.value_partition_capacity = valuePartitionCapacity ?? 0
        options.schema_identifier.schema_identifier_kind = SXML_EXI_SCHEMA_IDENTIFIER_ABSENT
        return options
    }
}

private func invalidArgument(_ description: String) -> SxmlError {
    SxmlError(
        status: .invalidArgument, codeNamespaceURI: "", codeLocalName: "", codePrefix: "",
        description: description, sourceName: "", lineNumber: 0, columnNumber: 0)
}

/// The name of a self-contained element, an NCName or Q{uri}local.
private func selfContainedName(_ core: CoreProcessor, _ call: CoreCall, _ name: String) throws
    -> sxml_name_identifier
{
    var namespaceURI = ""
    var localName = name
    if name.count > 2 && name.hasPrefix("Q{") {
        if let close = name.dropFirst(2).firstIndex(of: "}") {
            namespaceURI = String(name[name.index(name.startIndex, offsetBy: 2)..<close])
            localName = String(name[name.index(after: close)...])
        } else {
            localName = ""
        }
    }
    if localName.isEmpty || localName.contains(":") || localName.contains("{") {
        throw invalidArgument("a self-contained element is named by an NCName or Q{uri}local")
    }
    return try core.internName(call, namespaceURI: namespaceURI, localName: localName)
}

extension Processor {
    /// Encodes a document or element node as an EXI 1.0 stream.
    public func encodeExi(_ node: Value, options: ExiOptions = ExiOptions()) throws -> [UInt8] {
        try enter()
        try check(node)
        let coreOptions = try options.coreOptions(for: self)
        return try withExtendedLifetime((node, options.schema)) {
            try core.calling { call in
                var count: UInt64 = 0
                try call.check(sxml_sequence_count(node.sequence, call.record, &count))
                var item = sxml_item()
                var root = sxml_node_reference()
                var description = sxml_node_description()
                guard count == 1,
                    sxml_sequence_get_item(node.sequence, sxml_item_request(), &item) == SXML_STATUS_OK,
                    sxml_item_get_node(item, &root) == SXML_STATUS_OK,
                    sxml_node_describe(root, &description) == SXML_STATUS_OK,
                    description.node_kind == SXML_NODE_KIND_DOCUMENT || description.node_kind == SXML_NODE_KIND_ELEMENT
                else {
                    throw invalidArgument("EXI encodes one document or element node")
                }
                let names = try options.selfContainedElements.map { try selfContainedName(core, call, $0) }
                var configuration = sxml_exi_encoder_configuration(allocator: core.allocator)
                var made: OpaquePointer?
                try call.check(sxml_exi_encoder_create(core.allocator, &configuration, &made))
                let encoder = made!
                defer { sxml_exi_encoder_destroy(encoder) }
                var request = sxml_exi_encode_request()
                request.root = root
                request.options = UnsafePointer(call.arena.pointer(to: coreOptions))
                request.schema = options.schema?.handle
                request.header_options = sxml_exi_header_options(
                    includes_cookie: options.includeCookie, includes_options: options.includeOptions,
                    includes_schema_identifier: options.includeSchemaId)
                request.canonicalization = sxml_exi_canonicalization(
                    is_canonical: options.canonical, omits_options_document: options.omitOptionsDocument,
                    uses_utc_time: options.utcTime)
                request.self_contained_elements = sxml_element_name_view(
                    element_names: call.arena.array(names), element_name_count: names.count)
                request.diagnostic = withUnsafeMutablePointer(to: &call.record.pointee.diagnostic) { $0 }
                return try core.writing(call, nil) { stream in
                    sxml_exi_encoder_encode(encoder, &request, stream)
                }
            }
        }
    }

    /// Decodes an EXI 1.0 stream into a document node.
    public func parseExi(_ bytes: [UInt8], uri: String? = nil,
                         options: ExiOptions = ExiOptions()) throws -> Value
    {
        try enter()
        let coreOptions = try options.coreOptions(for: self)
        let document = try withExtendedLifetime(options.schema) {
            try core.calling { call in
                var request = sxml_exi_decode_request()
                request.input = call.arena.view(bytes)
                request.options = UnsafePointer(call.arena.pointer(to: coreOptions))
                request.schema = options.schema?.handle
                let uriView = call.arena.view(uri ?? "")
                request.document_uri = uriView
                request.base_uri = uriView
                request.diagnostic = withUnsafeMutablePointer(to: &call.record.pointee.diagnostic) { $0 }
                var item = sxml_item()
                try call.check(sxml_processor_parse_exi_document(core.processor, &request, &item))
                return sxml_sequence_from_item(item)
            }
        }
        return adopt(document)
    }
}
