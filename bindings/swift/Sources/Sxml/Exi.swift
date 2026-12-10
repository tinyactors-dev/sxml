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

    func hostOptions(for processor: Processor) throws -> sxml_host_exi_options {
        if let schema, schema.processor !== processor {
            throw SxmlUsageError.valueOfAnotherProcessor
        }
        return sxml_host_exi_options(
            alignment: alignment.rawValue,
            preserves_comments: preserve.contains(.comments) ? 1 : 0,
            preserves_processing_instructions: preserve.contains(.processingInstructions) ? 1 : 0,
            preserves_dtd: preserve.contains(.dtd) ? 1 : 0,
            preserves_prefixes: preserve.contains(.prefixes) ? 1 : 0,
            preserves_lexical_values: preserve.contains(.lexicalValues) ? 1 : 0,
            is_fragment: fragment ? 1 : 0,
            is_strict: strict ? 1 : 0,
            allows_self_contained: selfContained ? 1 : 0,
            has_block_size: blockSize != nil ? 1 : 0,
            block_size: blockSize ?? 0,
            has_value_max_length: valueMaxLength != nil ? 1 : 0,
            value_max_length: valueMaxLength ?? 0,
            has_value_partition_capacity: valuePartitionCapacity != nil ? 1 : 0,
            value_partition_capacity: valuePartitionCapacity ?? 0,
            schema: schema?.handle)
    }
}

extension Processor {
    /// Encodes a document or element node as an EXI 1.0 stream.
    public func encodeExi(_ node: Value, options: ExiOptions = ExiOptions()) throws -> [UInt8] {
        try enter()
        try check(node)
        let hostOptions = try options.hostOptions(for: self)
        var scratch = Scratch(processor: handle)
        defer { scratch.release() }
        let nameViews = try options.selfContainedElements.map { try scratch.view($0) }
        let namesPointer = try scratch.array(nameViews)
        var request = sxml_host_exi_encode_request(
            node: node.handle,
            options: hostOptions,
            includes_cookie: options.includeCookie ? 1 : 0,
            includes_options: options.includeOptions ? 1 : 0,
            is_canonical: options.canonical ? 1 : 0,
            includes_schema_identifier: options.includeSchemaId ? 1 : 0,
            omits_options_document: options.omitOptionsDocument ? 1 : 0,
            uses_utc_time: options.utcTime ? 1 : 0,
            self_contained_names: namesPointer,
            self_contained_name_count: UInt32(nameViews.count))
        let status = withExtendedLifetime((node, options.schema)) {
            sxml_host_exi_encode(handle, &request)
        }
        if status != SXML_STATUS_OK.rawValue {
            throw failure()
        }
        return outputBytes()
    }

    /// Decodes an EXI 1.0 stream into a document node.
    public func parseExi(_ bytes: [UInt8], uri: String? = nil,
                         options: ExiOptions = ExiOptions()) throws -> Value
    {
        try enter()
        let hostOptions = try options.hostOptions(for: self)
        var scratch = Scratch(processor: handle)
        defer { scratch.release() }
        var request = sxml_host_exi_parse_request(
            input: try scratch.view(bytes),
            document_uri: try scratch.view(optional: uri),
            options: hostOptions)
        let result = withExtendedLifetime(options.schema) {
            sxml_host_exi_parse(handle, &request)
        }
        return try adopt(result)
    }
}
