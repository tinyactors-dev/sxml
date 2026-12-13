// XQuery 4.0 with the Update Facility 3.0 (include/sxml/xquery.h; D216,
// D238). Golden: bindings/javascript/src/index.ts (compileQuery, XQuery,
// deliverUpdates).
internal import CSxmlHost

/// A tree an updating query changed (XQuery Update Facility 3.0,
/// upd:applyUpdates): trees never change in sxml, so the update makes a
/// new tree; putting it where the original was is the host's.
public struct UpdatedTree {
    /// The root as the query read it: a document node you bound, or a
    /// parentless node.
    public let original: Value
    /// The root of the new tree with every change made.
    public let updated: Value
}

/// A document fn:put stores (XQUF 3.0, 6.1): writing it at uri is the
/// host's.
public struct PutDocument {
    /// fn:put's $uri resolved against the static base URI.
    public let uri: String
    public let node: Value
    /// fn:put's $params, or nil.
    public let parameters: Value?

    /// The node serialized with parameters (method xml without).
    public func serialize() throws -> String {
        let processor = node.processor
        if let parameters {
            return try processor.serializeWith(node, options: parameters)
        }
        let empty: [String: (any XdmInput)?] = [:]
        return try processor.serializeWith(node, options: try processor.value(empty))
    }
}

/// Receives what an updating query changed, after the evaluation and in
/// the order of each tree's first update; documents fn:put stores come
/// last. Without putDocument, fn:put raises FOUP0002. What a closure does
/// not take is released.
public struct UpdateSink {
    public var updatedTree: ((UpdatedTree) throws -> Void)?
    public var putDocument: ((PutDocument) throws -> Void)?

    public init(updatedTree: ((UpdatedTree) throws -> Void)? = nil,
                putDocument: ((PutDocument) throws -> Void)? = nil)
    {
        self.updatedTree = updatedTree
        self.putDocument = putDocument
    }
}

extension Processor {
    /// Compiles an XQuery 4.0 main module, with the library modules it
    /// imports (the resolver is asked for them, kind `.xqueryModule`), for
    /// evaluating it many times.
    /// - Parameters:
    ///   - namespaces: prefix to URI, added to XQuery's predeclared
    ///     prefixes and to those of the processor's features; the prolog
    ///     may rebind them.
    ///   - baseURI: the static base URI, against which module locations
    ///     and fn:doc resolve.
    public func compileQuery(_ query: String, namespaces: [String: String] = [:],
                             baseURI: String? = nil) throws -> XQuery
    {
        try enter()
        let compiled = try core.calling { call in
            var configuration = sxml_xquery_query_configuration()
            configuration.processor = core.processor
            configuration.expression_text = call.arena.view(query)
            configuration.source_name = call.arena.view("query")
            configuration.static_context.namespace_bindings = try core.namespaceBindings(call, namespaces)
            configuration.static_context.static_base_uri = call.arena.view(baseURI ?? "")
            configuration.error_record = call.record
            var made: OpaquePointer?
            try call.check(sxml_xquery_query_create(core.allocator, &configuration, &made))
            return made!
        }
        return XQuery(processor: self, handle: compiled)
    }

    /// The bindings of variables, by name, to values made from their data
    /// (kept in made), in the order of their names.
    func bindings(_ variables: [String: (any XdmInput)?], made: inout [Value]) throws
        -> [(String, sxml_sequence)]
    {
        var bindings: [(String, sxml_sequence)] = []
        for (name, data) in variables.sorted(by: { $0.key < $1.key }) {
            let value = try input(data, made: &made)
            made.append(value)
            bindings.append((name, value.sequence))
        }
        return bindings
    }
}

/// A compiled XQuery 4.0 main module (include/sxml/xquery.h). It keeps its
/// processor alive.
public final class XQuery {
    public let processor: Processor
    /// Whether its body is an updating expression (XQUF 3.0, 2.2): its
    /// result is then empty and its changes go to the update sink.
    public let isUpdating: Bool
    let handle: OpaquePointer

    init(processor: Processor, handle: OpaquePointer) {
        self.processor = processor
        self.handle = handle
        isUpdating = sxml_xquery_query_is_updating(handle)
    }

    deinit {
        sxml_xquery_query_destroy(handle)
    }

    /// Evaluates the query; the result is a new value.
    /// - Parameters:
    ///   - context: the initial context value; nil means none (XPDY0002
    ///     when the query needs it).
    ///   - variables: the external variables the prolog declares (XQuery
    ///     4.0, 5.16), by NCName or Q{uri}local; names it does not declare
    ///     are ignored, and a declared one without a value takes its
    ///     default.
    ///   - updates: for an updating query, receives the changed trees and
    ///     fn:put's documents after the evaluation.
    ///   - messages: receives fn:trace and fn:message output after the
    ///     evaluation, also when it throws.
    public func evaluate(context: (any XdmInput)? = nil,
                         variables: [String: (any XdmInput)?] = [:],
                         updates: UpdateSink? = nil,
                         messages: ((Message) throws -> Void)? = nil) throws -> Value
    {
        try processor.enter()
        var made: [Value] = []
        let contextValue = try context.map { try processor.input($0, made: &made) }
        let bindings = try processor.bindings(variables, made: &made)
        let sink = QueryUpdates(processor: processor)
        var messageList: [Message] = []
        let core = processor.core
        let result: Result<Value, any Error> = withExtendedLifetime((contextValue, made)) {
            Result {
                try core.calling { call in
                    let operations = sxml_xquery_update_sink_operations(
                        receive_updated_tree: queryUpdateSinkOperations.pointee.receive_updated_tree,
                        receive_put_document: updates?.putDocument == nil
                            ? nil : queryUpdateSinkOperations.pointee.receive_put_document)
                    let (traceSink, messageSink) = core.traceSink(call)
                    defer { messageList = messageSink.messages }
                    var request = sxml_xquery_evaluation_request()
                    if let contextValue {
                        request.dynamic_context.has_context_value = true
                        request.dynamic_context.context_value = contextValue.sequence
                    }
                    request.dynamic_context.variable_bindings = try core.variableBindings(call, bindings)
                    request.dynamic_context.trace_sink = traceSink
                    request.error_record = call.record
                    request.update_sink = sxml_xquery_update_sink(
                        state: call.state(sink), operations: call.arena.pointer(to: operations))
                    var sequence = sxml_sequence()
                    try call.check(sxml_xquery_query_evaluate(handle, &request, &sequence))
                    return processor.adopt(sequence)
                }
            }
        }
        if let messages {
            for message in messageList {
                try messages(message)
            }
        }
        for update in sink.updates {
            switch update {
            case .tree(let tree):
                try updates?.updatedTree?(tree)
            case .put(let document):
                try updates?.putDocument?(document)
            }
        }
        return try result.get()
    }

    /// Serializes a value with the serialization parameters the query's
    /// output declarations give (XQuery 4.0, 5.22: method xml unless they
    /// name another). `Value.serialize(_:)` takes its own options instead.
    public func serialize(_ value: Value) throws -> String {
        try serializeOutput(value, sink: nil)
    }

    /// Serializes a value as `serialize(_:)` does, into sink a chunk at a
    /// time.
    public func serialize(_ value: Value, to sink: some OutputSink) throws {
        _ = try serializeOutput(value, sink: sink)
    }

    private func serializeOutput(_ value: Value, sink: (any OutputSink)?) throws -> String {
        try processor.enter()
        try processor.check(value)
        let router = sink.map { OutputRouter($0) }
        let core = processor.core
        let bytes = try router.finishing {
            try withExtendedLifetime(value) {
                try core.calling { call in
                    let request = call.arena.pointer(to: sxml_serialization_request())
                    request.pointee.value = value.sequence
                    request.pointee.serialization_parameters = sxml_xquery_query_get_serialization_parameters(handle)
                    request.pointee.error_record = call.record
                    return try core.writing(call, processor.chunked(router)) { stream in
                        sxml_serialize_sequence(core.itemHeap, request, stream)
                    }
                }
            }
        }
        return String(decoding: bytes, as: UTF8.self)
    }

    /// Evaluates the query and serializes its result as `serialize(_:)`
    /// does.
    public func run(context: (any XdmInput)? = nil, variables: [String: (any XdmInput)?] = [:],
                    updates: UpdateSink? = nil,
                    messages: ((Message) throws -> Void)? = nil) throws -> String
    {
        try serialize(
            try evaluate(context: context, variables: variables, updates: updates, messages: messages))
    }

    /// Evaluates the query and serializes its result into sink a chunk at
    /// a time.
    public func run(context: (any XdmInput)? = nil, variables: [String: (any XdmInput)?] = [:],
                    updates: UpdateSink? = nil,
                    messages: ((Message) throws -> Void)? = nil,
                    to sink: some OutputSink) throws
    {
        try serialize(
            try evaluate(context: context, variables: variables, updates: updates, messages: messages),
            to: sink)
    }

}

/// The updates a query's evaluation delivers, in order, for the caller's
/// sink after the call.
final class QueryUpdates {
    enum Update {
        case tree(UpdatedTree)
        case put(PutDocument)
    }

    let processor: Processor
    var updates: [Update] = []

    init(processor: Processor) {
        self.processor = processor
    }

    /// A value holding item, retained.
    func retained(_ item: sxml_item) -> Value {
        let sequence = sxml_sequence_from_item(item)
        sxml_sequence_retain(sequence)
        return processor.adopt(sequence)
    }
}

nonisolated(unsafe) let queryUpdateSinkOperations = operationsTable(
    sxml_xquery_update_sink_operations(
        receive_updated_tree: { state, tree in
            let sink = Unmanaged<QueryUpdates>.fromOpaque(state!).takeUnretainedValue()
            return sink.processor.core.callback {
                sink.updates.append(
                    .tree(
                        UpdatedTree(
                            original: sink.retained(tree!.pointee.original_root),
                            updated: sink.retained(tree!.pointee.updated_root))))
            }
        },
        receive_put_document: { state, document in
            let sink = Unmanaged<QueryUpdates>.fromOpaque(state!).takeUnretainedValue()
            let core = sink.processor.core
            return core.callback {
                let document = document!.pointee
                let parameters = try core.calling { call in
                    try core.isEmpty(call, document.serialization_parameters)
                        ? nil : sink.processor.adopt(core.retain(document.serialization_parameters))
                }
                sink.updates.append(
                    .put(
                        PutDocument(
                            uri: text(of: document.uri), node: sink.retained(document.node),
                            parameters: parameters)))
            }
        }))

@available(*, unavailable, message: "a processor is used by one thread at a time (D35)")
extension XQuery: Sendable {}
