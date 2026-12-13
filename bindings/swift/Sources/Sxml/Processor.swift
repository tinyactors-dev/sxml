// The Swift package's processor (D238): module Sxml over core's public
// headers (include/sxml/; D342), imported through the module map CSxmlHost
// with internal import, so that no C type is in the module's interface.
// Golden: bindings/javascript/src/index.ts (Sxml, Processor).
//
// Memory is ARC: every object that owns memory in core (Processor,
// XPathExpression, Value) releases it in deinit, and every object retains
// the processor that made it, so a processor is destroyed after the last
// of them. Threads (D35): a processor is used by one thread at a time, so
// none of these types is Sendable, and Swift 6 strict concurrency rejects
// sharing one across isolation domains at compile time.
internal import CSxmlHost

/// The library: its version and its optional features.
public enum Sxml {
    /// The library version, such as "0.2.0".
    public static let version = String(cString: sxml_version_text())

    /// The optional features the library has (include/sxml/processor.h,
    /// "Optional features"; D189): every one but EXPath File ("test" adds
    /// nothing; it checks that the list reaches the processor).
    public static let features: [String] = {
        let all = sxml_all_optional_features()
        return (0..<all.optional_feature_count).map { featureIndex in
            text(of: sxml_optional_feature_get_name(all.optional_features[featureIndex]))
        }
    }()
}

/// A processor (include/sxml/processor.h): its name pool, types and items.
/// Values and expressions belong to the processor that made them and keep
/// it alive.
public final class Processor {
    let core: CoreProcessor
    /// parse-json($json), compiled when first needed.
    private var jsonExpression: (OpaquePointer, [sxml_name_identifier])?
    /// The bundle mountBundle mounted, kept alive while it is.
    var mountedBundle: SxmlBundle?
    /// For tests: told the allocations left when the processor is
    /// destroyed (0 unless the package or sxml leaked).
    var leakObserver: ((Int) -> Void)?

    /// Makes a processor.
    /// - Parameters:
    ///   - resolver: answers fn:doc and the other resource functions;
    ///     default: nothing is available.
    ///   - features: the optional features the processor may use, by name,
    ///     each one of `Sxml.features`; nil: every one.
    ///   - collationData: the DUCET for the uca-collation feature.
    ///   - locations: whether parsed nodes retain line and column numbers.
    ///   - outputChunkByteCount: the size of the chunks an `OutputSink`
    ///     receives, at least 1.
    ///   - stepLimit: maximum evaluation steps per call (0 for unlimited).
    ///   - failingAllocationNumber: for tests, fails this allocation
    ///     (counted from 1) with out of memory; 0 fails none.
    public init(resolver: Resolver? = nil, features: Set<String>? = nil,
                collationData: CollationData = .bundled,
                locations: SourceLocationPolicy = .automatic,
                outputChunkByteCount: Int = 65536,
                stepLimit: UInt64 = 0,
                failingAllocationNumber: Int = 0) throws {
        guard outputChunkByteCount >= 1, outputChunkByteCount <= Int(UInt32.max) else {
            throw SxmlUsageError.unsupportedInput("an outputChunkByteCount of \(outputChunkByteCount)")
        }
        let selected = features ?? Set(Sxml.features)
        for name in selected where !Sxml.features.contains(name) {
            throw SxmlUsageError.unknownFeature(name)
        }
        core = try CoreProcessor(
            resolver: resolver, features: selected, collationData: collationData,
            locations: locations, outputChunkByteCount: outputChunkByteCount,
            stepLimit: stepLimit, failingAllocationNumber: failingAllocationNumber)
    }

    deinit {
        if let jsonExpression {
            sxml_xpath_expression_destroy(jsonExpression.0)
        }
        let leakedAllocationCount = core.destroy()
        leakObserver?(leakedAllocationCount)
    }

    /// Parses an XML document and returns its document node.
    public func parse(_ xml: String, uri: String? = nil) throws -> Value {
        try parseDocument(xml.utf8, uri: uri)
    }

    /// Parses an XML document in any encoding it declares.
    public func parse(_ xml: [UInt8], uri: String? = nil) throws -> Value {
        try parseDocument(xml, uri: uri)
    }

    /// Compiles an XPath 4.0 expression, for evaluating it many times.
    /// - Parameters:
    ///   - variables: the external variables, as NCNames or Q{uri}local,
    ///     each item()*.
    ///   - namespaces: prefix to URI; the prefix "" sets the default element
    ///     namespace. Added to the predeclared prefixes and to those of the
    ///     processor's features, which they may rebind.
    ///   - baseURI: the static base URI, against which fn:doc resolves.
    public func compile(_ expression: String, variables: [String] = [],
                        namespaces: [String: String] = [:], baseURI: String? = nil) throws
        -> XPathExpression
    {
        try enter()
        let (compiled, names) = try core.compile(
            expression, variables: variables, namespaces: namespaces, baseURI: baseURI)
        return XPathExpression(processor: self, handle: compiled, names: names, variables: variables)
    }

    /// Compiles and evaluates an expression once; its variables are the
    /// keys of variables.
    public func evaluate(_ expression: String, context: (any XdmInput)? = nil,
                         variables: [String: (any XdmInput)?] = [:],
                         namespaces: [String: String] = [:], baseURI: String? = nil) throws -> Value
    {
        let compiled = try compile(
            expression, variables: Array(variables.keys), namespaces: namespaces, baseURI: baseURI)
        return try compiled.evaluate(context: context, variables: variables)
    }

    /// Converts data to a value (see `XdmInput`): a Value of this processor
    /// as it is, a String as an xs:string, other data as fn:parse-json
    /// reads its JSON text (map keys in code point order).
    public func value(_ data: (any XdmInput)?) throws -> Value {
        if let value = data as? Value {
            try check(value)
            return value
        }
        try enter()
        if let string = data as? String {
            return try stringValue(string)
        }
        let json = try stringValue(try jsonText(of: data))
        if jsonExpression == nil {
            jsonExpression = try core.compile(
                "parse-json($json)", variables: ["json"], namespaces: [:], baseURI: nil)
        }
        let (expression, names) = jsonExpression!
        return try withExtendedLifetime(json) {
            try adopt(core.evaluate(expression, names: names, context: nil, values: [json.sequence]))
        }
    }

    /// Serializes a value: by the adaptive method without options, else as
    /// fn:serialize with them (method xml unless they name another). Keys
    /// may be camelCase (omitXmlDeclaration); yes/no parameters take Bool.
    public func serialize(_ value: Value, options: [String: (any XdmInput)?]? = nil) throws
        -> String
    {
        try enter()
        try check(value)
        let optionsValue = try serializationOptions(options)
        return try serializeWith(value, options: optionsValue)
    }

    /// Serializes a value as `serialize(_:options:)` does, into sink a
    /// chunk at a time.
    public func serialize(_ value: Value, options: [String: (any XdmInput)?]? = nil,
                          to sink: some OutputSink) throws
    {
        try enter()
        try check(value)
        let optionsValue = try serializationOptions(options)
        _ = try serializeWith(value, options: optionsValue, sink: sink)
    }

    /// The allocations the processor holds, for leak checks in tests.
    public func liveAllocationCount() -> Int {
        core.liveAllocationCount
    }

    // ------------------------------------------------------- For the package

    /// Checks that the processor may be used now, and clears the
    /// resolver's error of an earlier call.
    func enter() throws {
        if core.isInCallback {
            throw SxmlUsageError.resolverUsesProcessor
        }
        core.callbackFailure = nil
    }

    func check(_ value: Value) throws {
        if value.processor !== self {
            throw SxmlUsageError.valueOfAnotherProcessor
        }
    }

    /// A value owning sequence.
    func adopt(_ sequence: sxml_sequence) -> Value {
        Value(processor: self, sequence: sequence)
    }

    func input(_ data: (any XdmInput)?, made: inout [Value]) throws -> Value {
        if let value = data as? Value {
            try check(value)
            return value
        }
        let value = try self.value(data)
        made.append(value)
        return value
    }

    func serializationOptions(_ options: [String: (any XdmInput)?]?) throws -> Value? {
        guard let options else {
            return nil
        }
        var parameters: [String: (any XdmInput)?] = [:]
        for (key, parameter) in options {
            parameters[kebabCase(key)] = parameter
        }
        return try value(parameters)
    }

    /// The chunked output of a call that writes to router, if any.
    func chunked(_ router: OutputRouter?) -> ChunkedOutput? {
        router.map { ChunkedOutput($0, capacity: core.outputChunkByteCount) }
    }

    func serializeWith(_ value: Value, options: Value?, sink: (any OutputSink)? = nil) throws
        -> String
    {
        try enter()
        let router = sink.map { OutputRouter($0) }
        let bytes = try router.finishing {
            try withExtendedLifetime((value, options)) {
                try core.serialize(value.sequence, options: options?.sequence, output: chunked(router))
            }
        }
        return String(decoding: bytes, as: UTF8.self)
    }

    // ------------------------------------------------------------- Private

    private func parseDocument<Bytes: Collection>(_ bytes: Bytes, uri: String?) throws -> Value
    where Bytes.Element == UInt8 {
        try enter()
        return adopt(try core.parse(bytes, uri: uri))
    }

    private func stringValue(_ string: String) throws -> Value {
        adopt(try core.string(string))
    }
}

@available(*, unavailable, message: "a processor is used by one thread at a time (D35)")
extension Processor: Sendable {}

/// omitXmlDeclaration as omit-xml-declaration.
private func kebabCase(_ key: String) -> String {
    var result = ""
    for character in key {
        if character.isUppercase {
            result += "-" + character.lowercased()
        } else {
            result.append(character)
        }
    }
    return result
}

