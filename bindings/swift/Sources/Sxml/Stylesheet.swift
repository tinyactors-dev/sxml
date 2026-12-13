// XSLT 4.0 (include/sxml/xslt.h; D216, D238). ResultDelivery is generated
// in Generated.swift from bindings/host/api.xml.
internal import CSxmlHost

/// The initial mode of a transformation (XSLT 4.0, 2.4.3): a mode by
/// NCName or Q{uri}local, or the unnamed mode. A string literal names a
/// mode.
public enum InitialMode: Sendable, Equatable, ExpressibleByStringLiteral {
    case named(String)
    case unnamed

    public init(stringLiteral name: String) {
        self = .named(name)
    }
}

/// A secondary result: what one xsl:result-document made (XSLT 4.0, 26.2).
public struct ResultDocument {
    /// Its href resolved against the base output URI.
    public let uri: String
    /// `.serialized`: the text.
    public let output: String?
    /// `.raw` and `.tree`: the value.
    public let value: Value?
}

/// What a transformation made.
public struct TransformResult {
    /// The principal result serialized (`.serialized`).
    public let output: String?
    /// The principal result as a value (`.raw`, `.tree`).
    public let value: Value?
    /// In the order they completed.
    public let resultDocuments: [ResultDocument]
}

extension Processor {
    /// Compiles an XSLT 4.0 stylesheet, with the modules it includes and
    /// imports (kind `.xsltModule`) and the packages it uses (kind
    /// `.xsltPackage`), for running it many times.
    /// - Parameters:
    ///   - baseURI: the principal module's URI, against which xsl:include,
    ///     xsl:import and fn:doc resolve.
    ///   - staticParameters: static parameters (XSLT 4.0, 9.6), by NCName
    ///     or Q{uri}local.
    public func compileStylesheet(_ stylesheet: String, baseURI: String? = nil,
                                  staticParameters: [String: (any XdmInput)?] = [:]) throws
        -> Stylesheet
    {
        try compileStylesheetText(stylesheet.utf8, baseURI: baseURI, staticParameters: staticParameters)
    }

    /// Compiles a stylesheet in any encoding it declares.
    public func compileStylesheet(_ stylesheet: [UInt8], baseURI: String? = nil,
                                  staticParameters: [String: (any XdmInput)?] = [:]) throws
        -> Stylesheet
    {
        try compileStylesheetText(stylesheet, baseURI: baseURI, staticParameters: staticParameters)
    }

    private func compileStylesheetText<Bytes: Collection>(
        _ bytes: Bytes, baseURI: String?, staticParameters: [String: (any XdmInput)?]
    ) throws -> Stylesheet where Bytes.Element == UInt8 {
        try enter()
        var made: [Value] = []
        let bindings = try self.bindings(staticParameters, made: &made)
        let compiled = try withExtendedLifetime(made) {
            try core.calling { call in
                var configuration = sxml_xslt_stylesheet_configuration()
                configuration.processor = core.processor
                configuration.principal_module_text = call.arena.view(bytes)
                configuration.static_parameters = try core.variableBindings(call, bindings)
                configuration.static_context.static_base_uri = call.arena.view(baseURI ?? "")
                configuration.principal_module_source = SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT
                configuration.error_record = call.record
                var made: OpaquePointer?
                try call.check(sxml_xslt_stylesheet_create(core.allocator, &configuration, &made))
                return made!
            }
        }
        return Stylesheet(processor: self, handle: compiled)
    }
}

/// A compiled XSLT 4.0 stylesheet (include/sxml/xslt.h). It keeps its
/// processor alive.
public final class Stylesheet {
    public let processor: Processor
    let handle: OpaquePointer

    init(processor: Processor, handle: OpaquePointer) {
        self.processor = processor
        self.handle = handle
    }

    deinit {
        sxml_xslt_stylesheet_destroy(handle)
    }

    /// Runs one transformation (XSLT 4.0, 2.3): applies templates to the
    /// source, or calls initialTemplate or initialFunction.
    /// - Parameters:
    ///   - source: the global context item (2.4.2): its document is the
    ///     default initial match selection.
    ///   - initialMatchSelection: the initial match selection, when it is
    ///     not the source.
    ///   - initialMode: default: the stylesheet's default mode.
    ///   - initialTemplate: calls this named template instead of applying
    ///     templates (2.4.4). Without source and initialMatchSelection,
    ///     xsl:initial-template is called.
    ///   - initialFunction: calls this public stylesheet function with
    ///     arguments instead (2.4.5).
    ///   - parameters: the stylesheet parameters.
    ///   - templateParameters, tunnelParameters: parameters of the initial
    ///     template or of the template rules.
    ///   - baseOutputURI: against which relative hrefs of
    ///     xsl:result-document resolve.
    ///   - delivery: the principal result's; `.serialized` by the
    ///     stylesheet's unnamed xsl:output.
    ///   - resultDocumentDelivery: the result documents'.
    ///   - serialization: serialization parameters replacing the unnamed
    ///     xsl:output's, as fn:serialize takes them (keys may be camelCase).
    ///   - messages: receives xsl:message and xsl:assert output after the
    ///     transformation, also when it throws.
    ///   - output: with delivery `.serialized`, receives the principal
    ///     result a chunk at a time as it is serialized, instead of
    ///     `TransformResult.output`.
    ///   - resultDocumentOutput: with resultDocumentDelivery `.serialized`,
    ///     chooses the sink of each result document by its URI as it
    ///     begins; nil gathers it as `ResultDocument.output`. A document
    ///     whose transformation fails while it is open is aborted.
    ///     Documents with a sink are not in `TransformResult.resultDocuments`.
    ///   - streamedSource: the absolute URI of a principal source to stream
    ///     (XSLT 4.0, 2.4.3): the resolver is asked for it (kind
    ///     `.xmlDocument`) and may answer with `.chunks`. When the initial
    ///     mode is streamable, its nodes are read as they are parsed and
    ///     never held whole. Applies templates; not with source or
    ///     initialMatchSelection.
    public func transform(
        source: (any XdmInput)? = nil,
        initialMatchSelection: (any XdmInput)? = nil,
        initialMode: InitialMode? = nil,
        initialTemplate: String? = nil,
        initialFunction: String? = nil,
        arguments: [(any XdmInput)?] = [],
        parameters: [String: (any XdmInput)?] = [:],
        templateParameters: [String: (any XdmInput)?] = [:],
        tunnelParameters: [String: (any XdmInput)?] = [:],
        baseOutputURI: String? = nil,
        delivery: ResultDelivery = .serialized,
        resultDocumentDelivery: ResultDelivery = .serialized,
        serialization: [String: (any XdmInput)?]? = nil,
        messages: ((Message) throws -> Void)? = nil,
        output: (any OutputSink)? = nil,
        resultDocumentOutput: ((String) throws -> (any OutputSink)?)? = nil,
        streamedSource: String? = nil
    ) throws -> TransformResult {
        try transform(
            invocation: nil, source: source, initialMatchSelection: initialMatchSelection,
            initialMode: initialMode, initialTemplate: initialTemplate, initialFunction: initialFunction,
            arguments: arguments, parameters: parameters, templateParameters: templateParameters,
            tunnelParameters: tunnelParameters, baseOutputURI: baseOutputURI, delivery: delivery,
            resultDocumentDelivery: resultDocumentDelivery, serialization: serialization,
            messages: messages, output: output, resultDocumentOutput: resultDocumentOutput,
            streamedSource: streamedSource)
    }

    /// Runs a transformation as `transform` does, with the invocation it
    /// names (nil: the one its inputs select).
    func transform(
        invocation forcedInvocation: sxml_xslt_invocation_kind?,
        source: (any XdmInput)? = nil,
        initialMatchSelection: (any XdmInput)? = nil,
        initialMode: InitialMode? = nil,
        initialTemplate: String? = nil,
        initialFunction: String? = nil,
        arguments: [(any XdmInput)?] = [],
        parameters: [String: (any XdmInput)?] = [:],
        templateParameters: [String: (any XdmInput)?] = [:],
        tunnelParameters: [String: (any XdmInput)?] = [:],
        baseOutputURI: String? = nil,
        delivery: ResultDelivery = .serialized,
        resultDocumentDelivery: ResultDelivery = .serialized,
        serialization: [String: (any XdmInput)?]? = nil,
        messages: ((Message) throws -> Void)? = nil,
        output: (any OutputSink)? = nil,
        resultDocumentOutput: ((String) throws -> (any OutputSink)?)? = nil,
        streamedSource: String? = nil
    ) throws -> TransformResult {
        if output != nil && delivery != .serialized {
            throw SxmlUsageError.unsupportedInput("an output sink without delivery .serialized")
        }
        if streamedSource != nil && (source != nil || initialMatchSelection != nil) {
            throw SxmlUsageError.unsupportedInput(
                "a streamed source beside a source or initial match selection")
        }
        try processor.enter()
        var made: [Value] = []
        let sourceValue = try source.map { try processor.input($0, made: &made) }
        let selection = try initialMatchSelection.map { try processor.input($0, made: &made) }
        var argumentValues: [Value] = []
        for argument in arguments {
            argumentValues.append(try processor.input(argument, made: &made))
        }
        let serializationValue = try processor.serializationOptions(serialization)
        let stylesheetBindings = try processor.bindings(parameters, made: &made)
        let templateBindings = try processor.bindings(templateParameters, made: &made)
        let tunnelBindings = try processor.bindings(tunnelParameters, made: &made)
        // XSLT 4.0, 2.3: a function call, a named template (also
        // xsl:initial-template without anything to apply templates to), or
        // apply-templates.
        let invocation: sxml_xslt_invocation_kind
        if let forcedInvocation {
            invocation = forcedInvocation
        } else if initialFunction != nil {
            invocation = SXML_XSLT_INVOCATION_KIND_CALL_FUNCTION
        } else if initialTemplate != nil
            || (source == nil && initialMatchSelection == nil && streamedSource == nil)
        {
            invocation = SXML_XSLT_INVOCATION_KIND_CALL_TEMPLATE
        } else {
            invocation = SXML_XSLT_INVOCATION_KIND_APPLY_TEMPLATES
        }
        var modeName: String?
        if case .named(let name) = initialMode {
            modeName = name
        }
        // With a sink, the serialized results are written in chunks (D294).
        let writesDocuments = resultDocumentOutput != nil && resultDocumentDelivery == .serialized
        let router = output != nil || writesDocuments
            ? OutputRouter(output, openDocument: resultDocumentOutput) : nil
        let chunked = processor.chunked(router)
        let core = processor.core
        var messageList: [Message] = []
        var collected: [ResultDocument] = []
        let outcome: Result<(Value, [UInt8]), any Error> = withExtendedLifetime(
            (sourceValue, selection, argumentValues, serializationValue, made)
        ) {
            Result {
                try core.calling { call in
                    func name(_ name: String?) throws -> sxml_name_identifier {
                        try name.map { try core.internName(call, $0) } ?? sxml_name_identifier()
                    }
                    let definition = call.arena.pointer(to: sxml_xslt_output_definition())
                    try call.check(sxml_xslt_stylesheet_get_output_definition(handle, sxml_name_identifier(), definition))
                    if let serializationValue {
                        try call.check(
                            core.readSerializationParameters(
                                call, serializationValue.sequence,
                                withUnsafeMutablePointer(to: &definition.pointee.serialization_parameters) { $0 }))
                        definition.pointee.has_serialization_method = true
                    }
                    var collectorConfiguration = sxml_xslt_result_document_collector_configuration()
                    collectorConfiguration.allocator = core.allocator
                    collectorConfiguration.result_delivery = sxml_xslt_result_delivery(
                        rawValue: resultDocumentDelivery.rawValue)
                    var made: OpaquePointer?
                    try call.check(
                        sxml_xslt_result_document_collector_create(core.allocator, &collectorConfiguration, &made))
                    let collector = made!
                    defer { sxml_xslt_result_document_collector_destroy(collector) }
                    let (traceSink, messageSink) = core.traceSink(call)
                    defer { messageList = messageSink.messages }
                    var request = sxml_xslt_transformation_request()
                    if let sourceValue {
                        request.dynamic_context.has_context_value = true
                        request.dynamic_context.context_value = sourceValue.sequence
                    }
                    request.dynamic_context.variable_bindings = try core.variableBindings(call, stylesheetBindings)
                    request.dynamic_context.trace_sink = traceSink
                    if let selection {
                        request.has_initial_match_selection = true
                        request.initial_match_selection = selection.sequence
                    }
                    request.template_parameters = try core.variableBindings(call, templateBindings)
                    request.tunnel_parameters = try core.variableBindings(call, tunnelBindings)
                    let sequences = argumentValues.map { $0.sequence }
                    request.function_arguments = sxml_sequence_view(
                        sequences: call.arena.array(sequences), sequence_count: sequences.count)
                    if let streamedSource {
                        request.streamed_source_uri = call.arena.view(streamedSource)
                    }
                    request.base_output_uri = call.arena.view(baseOutputURI ?? "")
                    request.output_definition = UnsafePointer(definition)
                    request.error_record = call.record
                    request.initial_mode_name = try name(modeName)
                    request.initial_template_name = try name(initialTemplate)
                    request.initial_function_name = try name(initialFunction)
                    request.invocation_kind = invocation
                    request.result_delivery = sxml_xslt_result_delivery(rawValue: delivery.rawValue)
                    request.selects_unnamed_mode = initialMode == .unnamed
                    var principal = sxml_sequence()
                    let bytes = try core.writing(call, chunked) { stream in
                        request.output_stream = stream
                        if writesDocuments, let chunked {
                            request.result_document_handler = sxml_xslt_result_document_handler(
                                state: call.state(DocumentWriter(core: core, output: chunked, stream: stream)),
                                operations: documentWriterOperations)
                        } else {
                            request.result_document_handler = sxml_xslt_result_document_collector_as_handler(collector)
                        }
                        let coreStatus = sxml_xslt_stylesheet_transform(handle, &request, &principal)
                        let count = sxml_xslt_result_document_collector_get_result_document_count(collector)
                        for index in 0..<count {
                            var document = sxml_xslt_collected_result_document()
                            if sxml_xslt_result_document_collector_get_result_document(collector, index, &document)
                                != SXML_STATUS_OK
                            {
                                continue
                            }
                            let value = resultDocumentDelivery == .serialized
                                ? nil : processor.adopt(core.retain(document.value))
                            collected.append(
                                ResultDocument(
                                    uri: text(of: document.absolute_uri),
                                    output: value == nil ? text(of: document.serialized_bytes) : nil,
                                    value: value))
                        }
                        return coreStatus
                    }
                    return (processor.adopt(principal), bytes)
                }
            }
        }
        var failure: (any Error)?
        if case .failure(let error) = outcome {
            failure = error
        }
        if let router {
            do {
                try router.finish(failure: failure)
            } catch {
                failure = failure ?? error
            }
        }
        if let messages {
            for message in messageList {
                try messages(message)
            }
        }
        if let failure {
            throw failure
        }
        let (value, bytes) = try outcome.get()
        let resultDocuments = (router?.gathered ?? []) + collected
        if delivery == .serialized {
            let principal: String? =
                if output != nil {
                    nil
                } else if let router {
                    router.principalOutput
                } else {
                    String(decoding: bytes, as: UTF8.self)
                }
            return TransformResult(output: principal, value: nil, resultDocuments: resultDocuments)
        }
        return TransformResult(output: nil, value: value, resultDocuments: resultDocuments)
    }
}

/// A result document handler that writes each serialized result document
/// to the call's output stream, between marks for the router (D294).
final class DocumentWriter {
    unowned let core: CoreProcessor
    let output: ChunkedOutput
    let stream: sxml_output_stream

    init(core: CoreProcessor, output: ChunkedOutput, stream: sxml_output_stream) {
        self.core = core
        self.output = output
        self.stream = stream
    }
}

nonisolated(unsafe) let documentWriterOperations = operationsTable(
    sxml_xslt_result_document_handler_operations(
        open: { state, request, target in
            let writer = Unmanaged<DocumentWriter>.fromOpaque(state!).takeUnretainedValue()
            target!.pointee.output_stream = writer.stream
            target!.pointee.result_delivery = SXML_XSLT_RESULT_DELIVERY_SERIALIZED
            let uri = bytes(of: request!.pointee.absolute_uri)
            return writer.core.callback {
                try writer.output.mark(.resultDocumentOpened, uri: uri, isAbandoned: false)
            }
        },
        close: { state, document in
            let writer = Unmanaged<DocumentWriter>.fromOpaque(state!).takeUnretainedValue()
            let uri = bytes(of: document!.pointee.absolute_uri)
            let isAbandoned = document!.pointee.is_abandoned
            return writer.core.callback {
                try writer.output.mark(.resultDocumentClosed, uri: uri, isAbandoned: isAbandoned)
            }
        }))

@available(*, unavailable, message: "a processor is used by one thread at a time (D35)")
extension Stylesheet: Sendable {}

