// The package's layer over core (D342, D343): Swift calls the public
// headers of include/sxml/ directly through its C importer. CoreProcessor
// holds what a processor owns in core (its counting allocator, processor,
// output buffer and serialization parameter reader), answers core's
// resource resolver from the package's Resolver, and turns core's error
// records into SxmlError. Golden: bindings/kotlin/.../CoreProcessor.kt and
// bindings/javascript/src/core-processor.ts.
//
// Memory for one call's requests comes from a CoreArena (malloc), released
// when the call returns; what core makes comes from the processor's
// counting allocator, so the allocation-failure loop (D23) reaches it.
import Foundation
internal import CSxmlHost

/// Memory for the requests of one call: texts, arrays and structs whose
/// address core keeps while the call runs, freed together.
final class CoreArena {
    private var blocks: [UnsafeMutableRawPointer] = []

    deinit {
        for block in blocks {
            free(block)
        }
    }

    func allocate(byteCount: Int) -> UnsafeMutableRawPointer {
        guard let block = calloc(Swift.max(byteCount, 1), 1) else {
            fatalError("sxml: out of memory")
        }
        blocks.append(block)
        return block
    }

    func view<Bytes: Collection>(_ bytes: Bytes) -> sxml_byte_view where Bytes.Element == UInt8 {
        if bytes.isEmpty {
            return sxml_byte_view(bytes: nil, byte_count: 0)
        }
        let memory = allocate(byteCount: bytes.count)
        _ = UnsafeMutableRawBufferPointer(start: memory, count: bytes.count)
            .initializeMemory(as: UInt8.self, from: bytes)
        return sxml_byte_view(bytes: memory.assumingMemoryBound(to: UInt8.self), byte_count: bytes.count)
    }

    func view(_ text: String) -> sxml_byte_view {
        view(Array(text.utf8))
    }

    func pointer<T>(to value: T) -> UnsafeMutablePointer<T> {
        let memory = allocate(byteCount: MemoryLayout<T>.stride)
            .bindMemory(to: T.self, capacity: 1)
        memory.initialize(to: value)
        return memory
    }

    func array<T>(_ elements: [T]) -> UnsafeMutablePointer<T>? {
        if elements.isEmpty {
            return nil
        }
        let memory = allocate(byteCount: MemoryLayout<T>.stride * elements.count)
            .bindMemory(to: T.self, capacity: elements.count)
        memory.initialize(from: elements, count: elements.count)
        return memory
    }
}

/// The text of a view, decoded as UTF-8.
func text(of view: sxml_byte_view) -> String {
    guard let bytes = view.bytes, view.byte_count > 0 else {
        return ""
    }
    return String(decoding: UnsafeBufferPointer(start: bytes, count: view.byte_count), as: UTF8.self)
}

/// A copy of a view's bytes.
func bytes(of view: sxml_byte_view) -> [UInt8] {
    guard let bytes = view.bytes, view.byte_count > 0 else {
        return []
    }
    return Array(UnsafeBufferPointer(start: bytes, count: view.byte_count))
}

/// Splits an NCName or Q{uri}local into namespace URI and local name.
func splitName(_ name: String) -> (namespaceURI: String, localName: String) {
    guard name.hasPrefix("Q{"), let close = name.firstIndex(of: "}") else {
        return ("", name)
    }
    let uri = name[name.index(name.startIndex, offsetBy: 2)..<close]
    let local = name[name.index(after: close)...]
    if local.isEmpty || uri.contains("{") {
        return ("", name)
    }
    return (String(uri), String(local))
}

/// A static operations table at a stable address, as core keeps it.
func operationsTable<T>(_ operations: T) -> UnsafePointer<T> {
    let table = UnsafeMutablePointer<T>.allocate(capacity: 1)
    table.initialize(to: operations)
    return UnsafePointer(table)
}

extension Status {
    /// The status of a core status, by its name.
    init(core coreStatus: sxml_status) {
        var name = text(of: sxml_status_name(coreStatus))
        if name.hasPrefix("SXML_STATUS_") {
            name.removeFirst("SXML_STATUS_".count)
        }
        self = Status(rawValue: name) ?? .unknown
    }
}

/// One call into core: its arena, its error record, the objects whose
/// address core holds as callback state while it runs, and what to undo
/// when it returns.
final class CoreCall {
    unowned let core: CoreProcessor
    let arena = CoreArena()
    let record: UnsafeMutablePointer<sxml_error_record>
    private var kept: [AnyObject] = []
    private var finishers: [() -> Void] = []

    init(core: CoreProcessor) {
        self.core = core
        record = arena.pointer(to: sxml_error_record())
    }

    func check(_ coreStatus: sxml_status) throws {
        if coreStatus != SXML_STATUS_OK {
            throw core.failure(coreStatus, record: record)
        }
    }

    /// The state pointer of a callback object, kept alive for the call.
    func state(_ object: AnyObject) -> UnsafeMutableRawPointer {
        kept.append(object)
        return Unmanaged.passUnretained(object).toOpaque()
    }

    func finally(_ body: @escaping () -> Void) {
        finishers.append(body)
    }

    func finish() {
        for body in finishers.reversed() {
            body()
        }
        finishers = []
        kept = []
    }
}

/// A callback's Swift side: bytes to write.
final class CoreWriter {
    unowned let core: CoreProcessor
    let write: (UnsafeBufferPointer<UInt8>) throws -> Void

    init(core: CoreProcessor, write: @escaping (UnsafeBufferPointer<UInt8>) throws -> Void) {
        self.core = core
        self.write = write
    }
}

nonisolated(unsafe) let coreOutputStreamOperations = operationsTable(
    sxml_output_stream_operations(write: { state, bytes in
        let writer = Unmanaged<CoreWriter>.fromOpaque(state!).takeUnretainedValue()
        return writer.core.callback {
            try writer.write(UnsafeBufferPointer(start: bytes.bytes, count: bytes.byte_count))
        }
    }))

/// A byte reader over a chunk source a resolver answered with.
final class CoreReader {
    unowned let core: CoreProcessor
    let reader: ChunkReader

    init(core: CoreProcessor, reader: ChunkReader) {
        self.core = core
        self.reader = reader
    }
}

nonisolated(unsafe) let coreByteReaderOperations = operationsTable(
    sxml_byte_reader_operations(read: { state, buffer, reading in
        let reader = Unmanaged<CoreReader>.fromOpaque(state!).takeUnretainedValue()
        return reader.core.callback {
            let (count, isEnd) = try reader.reader.read(
                into: UnsafeMutableRawBufferPointer(start: buffer.bytes, count: buffer.byte_count))
            reading!.pointee.byte_count = count
            reading!.pointee.is_end = isEnd || count == 0
        }
    }))

nonisolated(unsafe) let coreResolverOperations = operationsTable(
    sxml_resource_resolver_operations(
        resolve: { state, request, resource in
            let core = Unmanaged<CoreProcessor>.fromOpaque(state!).takeUnretainedValue()
            return core.resolve(request!, resource!)
        },
        release: { state, resource in
            let core = Unmanaged<CoreProcessor>.fromOpaque(state!).takeUnretainedValue()
            core.release(resource!)
        }))

/// A trace sink's Swift side: the events of one call, as messages.
final class CoreTraceSink {
    unowned let core: CoreProcessor
    var messages: [Message] = []

    init(core: CoreProcessor) {
        self.core = core
    }
}

nonisolated(unsafe) let coreTraceSinkOperations = operationsTable(
    sxml_trace_sink_operations(receive: { state, event in
        let sink = Unmanaged<CoreTraceSink>.fromOpaque(state!).takeUnretainedValue()
        let event = event!.pointee
        let isXSLTMessage = event.trace_event_kind == SXML_TRACE_EVENT_KIND_XSLT_MESSAGE
        return sink.core.callback {
            var serialized: [UInt8] = []
            let arena = CoreArena()
            var request = sxml_serialization_request()
            request.value = event.value
            request.serialization_parameters.serialization_method =
                isXSLTMessage ? SXML_SERIALIZATION_METHOD_TEXT : SXML_SERIALIZATION_METHOD_ADAPTIVE
            request.error_record = arena.pointer(to: sxml_error_record())
            let writer = CoreWriter(core: sink.core) { serialized.append(contentsOf: $0) }
            let stream = sxml_output_stream(
                state: Unmanaged.passUnretained(writer).toOpaque(),
                operations: coreOutputStreamOperations)
            _ = withExtendedLifetime(writer) {
                sxml_serialize_sequence(sink.core.itemHeap, &request, stream)
            }
            sink.messages.append(
                Message(
                    text: String(decoding: serialized, as: UTF8.self),
                    code: text(of: isXSLTMessage ? event.error_code.local_name : event.label),
                    isTerminating: event.is_terminating,
                    sourceName: text(of: event.location.source_name),
                    lineNumber: Int(event.location.line_number),
                    columnNumber: Int(event.location.column_number)))
        }
    }))

/// What a processor owns in core.
final class CoreProcessor {
    private static let maximumExpansionByteCount = 4 * 1024 * 1024

    let resolver: Resolver?
    let collationData: CollationData
    let outputChunkByteCount: Int
    private let countingAllocator: OpaquePointer
    let allocator: sxml_allocator
    private(set) var processor: OpaquePointer?
    private(set) var itemHeap: OpaquePointer?
    private(set) var namePool: OpaquePointer?
    private var parameterReader: OpaquePointer?
    private var outputBuffer: OpaquePointer?
    private var readers: [UnsafeMutableRawPointer: CoreReader] = [:]
    private var answers: Set<UnsafeMutableRawPointer> = []
    private let noAnswer: sxml_byte_view
    private let arena = CoreArena()
    private var bundleResolver: OpaquePointer?
    private var bundleInterface = sxml_resource_resolver()
    private(set) var mountedBundle: OpaquePointer?
    private var callbackDepth = 0
    var callbackFailure: (any Error)?

    var isInCallback: Bool { callbackDepth > 0 }

    init(resolver: Resolver?, features: Set<String>, collationData: CollationData,
         locations: SourceLocationPolicy, outputChunkByteCount: Int, stepLimit: UInt64,
         failingAllocationNumber: Int) throws
    {
        self.resolver = resolver
        self.collationData = collationData
        self.outputChunkByteCount = outputChunkByteCount
        noAnswer = arena.view("The resolver has no such resource")
        let defaultAllocator = sxml_default_allocator()
        var countingConfiguration = sxml_counting_allocator_configuration(
            backing_allocator: defaultAllocator,
            failing_allocation_number: UInt64(Swift.max(failingAllocationNumber, 0)))
        var counting: OpaquePointer?
        guard sxml_counting_allocator_create(defaultAllocator, &countingConfiguration, &counting)
            == SXML_STATUS_OK, let counting
        else {
            throw SxmlError.outOfMemory
        }
        countingAllocator = counting
        allocator = sxml_counting_allocator_as_allocator(counting)
        let all = sxml_all_optional_features()
        var selected: [sxml_optional_feature] = []
        for index in 0..<all.optional_feature_count {
            let feature = all.optional_features[index]
            if features.contains(text(of: sxml_optional_feature_get_name(feature))) {
                selected.append(feature)
            }
        }
        var configuration = sxml_processor_configuration()
        configuration.allocator = allocator
        configuration.limits.xml_limits.maximum_entity_expansion_byte_count =
            CoreProcessor.maximumExpansionByteCount
        configuration.limits.maximum_evaluation_step_count = stepLimit
        configuration.resource_resolver = sxml_resource_resolver(
            state: Unmanaged.passUnretained(self).toOpaque(), operations: coreResolverOperations)
        configuration.clock = sxml_system_clock()
        configuration.source_location_policy = sxml_source_location_policy(rawValue: locations.rawValue)
        var made: OpaquePointer?
        var coreStatus = selected.withUnsafeBufferPointer { buffer in
            configuration.optional_features = sxml_optional_feature_view(
                optional_features: buffer.baseAddress, optional_feature_count: buffer.count)
            return sxml_processor_create(allocator, &configuration, &made)
        }
        if coreStatus == SXML_STATUS_OK, let made {
            processor = made
            itemHeap = sxml_processor_get_item_heap(made)
            namePool = sxml_processor_get_name_pool(made)
            var readerConfiguration = sxml_serialization_parameter_reader_configuration(
                allocator: allocator, item_heap: itemHeap)
            coreStatus = sxml_serialization_parameter_reader_create(
                allocator, &readerConfiguration, &parameterReader)
        }
        if coreStatus == SXML_STATUS_OK {
            var bufferConfiguration = sxml_output_buffer_configuration(
                allocator: allocator, maximum_byte_count: 0)
            coreStatus = sxml_output_buffer_create(allocator, &bufferConfiguration, &outputBuffer)
        }
        if coreStatus != SXML_STATUS_OK {
            _ = destroy()
            if coreStatus == SXML_STATUS_OUT_OF_MEMORY {
                throw SxmlError.outOfMemory
            }
            throw SxmlError(
                status: Status(core: coreStatus), codeNamespaceURI: "", codeLocalName: "",
                codePrefix: "", description: "", sourceName: "", lineNumber: 0, columnNumber: 0)
        }
    }

    var liveAllocationCount: Int {
        Int(sxml_counting_allocator_read_counts(countingAllocator).live_allocation_count)
    }

    /// Destroys what the processor owns; returns the allocations it leaked.
    func destroy() -> Int {
        if let itemHeap {
            sxml_item_heap_clear_raised_error(itemHeap)
        }
        if let outputBuffer {
            sxml_output_buffer_destroy(outputBuffer)
        }
        if let parameterReader {
            sxml_serialization_parameter_reader_destroy(parameterReader)
        }
        if let processor {
            sxml_processor_destroy(processor)
        }
        outputBuffer = nil
        parameterReader = nil
        processor = nil
        itemHeap = nil
        namePool = nil
        mount(nil)
        let leaked = liveAllocationCount
        sxml_counting_allocator_destroy(countingAllocator)
        for reader in readers.values {
            reader.reader.close()
        }
        readers = [:]
        for answer in answers {
            free(answer)
        }
        answers = []
        return leaked
    }

    func clearRaisedError() {
        sxml_item_heap_clear_raised_error(itemHeap)
    }

    func calling<Result>(_ body: (CoreCall) throws -> Result) throws -> Result {
        let call = CoreCall(core: self)
        defer { call.finish() }
        return try body(call)
    }

    // ------------------------------------------------------------ Callbacks

    /// Runs a callback's Swift side: a throw becomes INPUT_OUTPUT_FAILED,
    /// its error the call's failure.
    func callback(_ body: () throws -> Void) -> sxml_status {
        callbackDepth += 1
        defer { callbackDepth -= 1 }
        do {
            try body()
            return SXML_STATUS_OK
        } catch {
            if callbackFailure == nil {
                callbackFailure = error
            }
            return SXML_STATUS_INPUT_OUTPUT_FAILED
        }
    }

    /// The error of a failed call: a callback's error, or core's record.
    func failure(_ coreStatus: sxml_status, record: UnsafePointer<sxml_error_record>?) -> any Error {
        if let thrown = callbackFailure {
            callbackFailure = nil
            clearRaisedError()
            return thrown
        }
        let mapped = Status(core: coreStatus)
        let hasCode = record != nil && sxml_status_has_error_record(coreStatus)
        let code = record?.pointee.code
        let description = record.map { text(of: $0.pointee.diagnostic.description) } ?? ""
        let location = record?.pointee.diagnostic.location
        let error = SxmlError(
            status: mapped,
            codeNamespaceURI: hasCode ? text(of: code!.namespace_uri) : "",
            codeLocalName: hasCode ? text(of: code!.local_name) : "",
            codePrefix: hasCode ? text(of: code!.namespace_prefix) : "",
            description: mapped == .outOfMemory && description.isEmpty ? "Out of memory" : description,
            sourceName: location.map { text(of: $0.source_name) } ?? "",
            lineNumber: Int(location?.line_number ?? 0),
            columnNumber: Int(location?.column_number ?? 0))
        clearRaisedError()
        return error
    }

    // ------------------------------------------------------------ Resolver

    func mount(_ bundle: OpaquePointer?) {
        if let bundleResolver {
            sxml_bundle_resolver_destroy(bundleResolver)
            self.bundleResolver = nil
            mountedBundle = nil
        }
        guard let bundle else {
            return
        }
        var configuration = sxml_bundle_resolver_configuration()
        configuration.allocator = allocator
        configuration.bundle = bundle
        var made: OpaquePointer?
        if sxml_bundle_resolver_create(&configuration, &made) == SXML_STATUS_OK, let made {
            bundleResolver = made
            mountedBundle = bundle
            bundleInterface = sxml_bundle_resolver_as_resource_resolver(made)
        }
    }

    fileprivate func resolve(_ request: UnsafePointer<sxml_resource_request>,
                             _ resource: UnsafeMutablePointer<sxml_resource>) -> sxml_status
    {
        if bundleResolver != nil, let operations = bundleInterface.operations {
            let bundled = operations.pointee.resolve(bundleInterface.state, request, resource)
            if bundled != SXML_STATUS_OK || resource.pointee.resource_form != SXML_RESOURCE_FORM_NONE {
                return bundled
            }
        }
        let kinds = ResourceKind.allCases
        let kindIndex = Int(request.pointee.resource_kind.rawValue)
        let asked = ResourceRequest(
            kind: kindIndex < kinds.count ? kinds[kindIndex] : .xmlDocument,
            uriReference: text(of: request.pointee.uri_reference),
            absoluteURI: text(of: request.pointee.absolute_uri))
        var answer: [UInt8]?
        if let resolver {
            var reader: ChunkReader?
            let coreStatus = callback {
                switch try resolver(asked) {
                case nil:
                    break
                case .text(let text):
                    answer = Array(text.utf8)
                case .bytes(let content):
                    answer = content
                case .chunks(let source):
                    // An XML document is read as it is parsed; the other
                    // kinds whole.
                    if asked.kind == .xmlDocument {
                        reader = ChunkReader(source)
                    } else {
                        answer = try ChunkReader.readWhole(source)
                    }
                }
            }
            if coreStatus != SXML_STATUS_OK {
                return coreStatus
            }
            if let reader {
                let state = CoreReader(core: self, reader: reader)
                let address = Unmanaged.passUnretained(state).toOpaque()
                readers[address] = state
                resource.pointee.resource_form = SXML_RESOURCE_FORM_BYTE_READER
                resource.pointee.byte_reader = sxml_byte_reader(
                    state: address, operations: coreByteReaderOperations)
                return SXML_STATUS_OK
            }
        }
        if answer == nil, asked.kind == .collationData, asked.absoluteURI == ducetURI {
            answer = collationData.servedBytes
        }
        guard let answer else {
            resource.pointee.resource_form = SXML_RESOURCE_FORM_NONE
            resource.pointee.description = noAnswer
            return SXML_STATUS_OK
        }
        guard let memory = malloc(Swift.max(answer.count, 1)) else {
            return SXML_STATUS_OUT_OF_MEMORY
        }
        answer.withUnsafeBytes { source in
            if let baseAddress = source.baseAddress {
                memory.copyMemory(from: baseAddress, byteCount: source.count)
            }
        }
        answers.insert(memory)
        resource.pointee.resource_form = SXML_RESOURCE_FORM_BYTES
        resource.pointee.content = sxml_byte_view(
            bytes: memory.assumingMemoryBound(to: UInt8.self), byte_count: answer.count)
        return SXML_STATUS_OK
    }

    fileprivate func release(_ resource: UnsafePointer<sxml_resource>) {
        if resource.pointee.resource_form == SXML_RESOURCE_FORM_BYTE_READER,
            let state = resource.pointee.byte_reader.state,
            let reader = readers.removeValue(forKey: state)
        {
            reader.reader.close()
            return
        }
        if let bytes = resource.pointee.content.bytes,
            answers.remove(UnsafeMutableRawPointer(mutating: bytes)) != nil
        {
            free(UnsafeMutableRawPointer(mutating: bytes))
            return
        }
        if bundleResolver != nil, let operations = bundleInterface.operations {
            operations.pointee.release(bundleInterface.state, resource)
        }
    }

    // --------------------------------------------------------------- Names

    func internNamespaceURI(_ call: CoreCall, _ namespaceURI: String) throws
        -> sxml_namespace_uri_identifier
    {
        var identifier = sxml_namespace_uri_identifier()
        try call.check(sxml_name_pool_intern_namespace_uri(namePool, call.arena.view(namespaceURI), &identifier))
        return identifier
    }

    func internName(_ call: CoreCall, namespaceURI: String, localName: String) throws
        -> sxml_name_identifier
    {
        var request = sxml_name_request(
            namespace_uri: try internNamespaceURI(call, namespaceURI),
            local_name: call.arena.view(localName))
        var identifier = sxml_name_identifier()
        try call.check(sxml_name_pool_intern_name(namePool, &request, &identifier))
        return identifier
    }

    func internName(_ call: CoreCall, _ name: String) throws -> sxml_name_identifier {
        let (namespaceURI, localName) = splitName(name)
        return try internName(call, namespaceURI: namespaceURI, localName: localName)
    }

    /// A name as Q{uri}local, or local without a namespace.
    func nameText(_ call: CoreCall, _ name: sxml_name_identifier) throws -> String {
        var parts = sxml_name_parts()
        try call.check(sxml_name_pool_get_name_parts(namePool, name, &parts))
        let localName = text(of: parts.local_name)
        if parts.namespace_uri.index == 0 {
            return localName
        }
        var namespaceURI = sxml_byte_view()
        try call.check(sxml_name_pool_get_namespace_uri(namePool, parts.namespace_uri, &namespaceURI))
        let uri = text(of: namespaceURI)
        return uri.isEmpty ? localName : "Q{\(uri)}\(localName)"
    }

    func namespaceBindings(_ call: CoreCall, _ namespaces: [String: String]) throws
        -> sxml_namespace_binding_view
    {
        var bindings: [sxml_namespace_binding] = []
        for (prefix, uri) in namespaces.sorted(by: { $0.key < $1.key }) {
            var prefixIdentifier = sxml_namespace_prefix_identifier()
            try call.check(
                sxml_name_pool_intern_namespace_prefix(namePool, call.arena.view(prefix), &prefixIdentifier))
            bindings.append(
                sxml_namespace_binding(
                    namespace_prefix: prefixIdentifier, namespace_uri: try internNamespaceURI(call, uri)))
        }
        return sxml_namespace_binding_view(
            namespace_bindings: call.arena.array(bindings), namespace_binding_count: bindings.count)
    }

    /// Variable bindings of names to sequences the caller keeps alive.
    func variableBindings(_ call: CoreCall, _ bindings: [(String, sxml_sequence)]) throws
        -> sxml_variable_binding_view
    {
        var elements: [sxml_variable_binding] = []
        for (name, value) in bindings {
            let identifier = try internName(call, name)
            if identifier.index == 0 {
                throw failure(SXML_STATUS_INVALID_ARGUMENT, record: nil)
            }
            elements.append(sxml_variable_binding(variable_name: identifier, value: value))
        }
        return sxml_variable_binding_view(
            variable_bindings: call.arena.array(elements), variable_binding_count: elements.count)
    }

    // -------------------------------------------------------------- Values

    func retain(_ sequence: sxml_sequence) -> sxml_sequence {
        sxml_sequence_retain(sequence)
        return sequence
    }

    func isEmpty(_ call: CoreCall, _ sequence: sxml_sequence) throws -> Bool {
        var emptiness = sxml_emptiness()
        try call.check(sxml_sequence_test_emptiness(sequence, call.record, &emptiness))
        return emptiness.is_empty
    }

    func parse<Bytes: Collection>(_ xml: Bytes, uri: String?) throws -> sxml_sequence
    where Bytes.Element == UInt8 {
        try calling { call in
            var request = sxml_xml_parse_request()
            request.input = call.arena.view(xml)
            let uriView = call.arena.view(uri ?? "")
            request.source_name = uriView
            request.document_uri = uriView
            request.base_uri = uriView
            request.diagnostic = withUnsafeMutablePointer(to: &call.record.pointee.diagnostic) { $0 }
            var document = sxml_item()
            try call.check(sxml_processor_parse_document(processor, &request, &document))
            return sxml_sequence_from_item(document)
        }
    }

    func string(_ text: String) throws -> sxml_sequence {
        if text.unicodeScalars.contains(where: { $0 == "\u{0}" || $0 == "\u{FFFE}" || $0 == "\u{FFFF}" }) {
            throw failure(SXML_STATUS_INVALID_ARGUMENT, record: nil)
        }
        return try calling { call in
            var string = sxml_string()
            try call.check(sxml_string_from_utf8(call.arena.view(text), &string))
            var request = sxml_atomic_item_request()
            request.type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING)
            request.datum.datum_kind = SXML_DATUM_KIND_STRING
            request.datum.datum_details.string = string
            var item = sxml_item()
            try call.check(sxml_atomic_item_make(itemHeap, &request, &item))
            return sxml_sequence_from_item(item)
        }
    }

    // ---------------------------------------------------------------- XPath

    func compile(_ expression: String, variables: [String], namespaces: [String: String],
                 baseURI: String?) throws -> (OpaquePointer, [sxml_name_identifier])
    {
        try calling { call in
            let names = try variables.map { try internName(call, $0) }
            let item = sxml_builtin_type_identifier(SXML_TYPE_ITEM)
            let declarations = names.map { name in
                sxml_variable_declaration(
                    variable_name: name,
                    declared_type: sxml_sequence_type(item_type: item, occurrence: SXML_OCCURRENCE_ZERO_OR_MORE))
            }
            var configuration = sxml_xpath_expression_configuration()
            configuration.processor = processor
            configuration.expression_text = call.arena.view(expression)
            configuration.source_name = call.arena.view("expression")
            configuration.static_context.namespace_bindings = try namespaceBindings(call, namespaces)
            configuration.static_context.static_base_uri = call.arena.view(baseURI ?? "")
            configuration.static_context.variable_declarations = sxml_variable_declaration_view(
                variable_declarations: call.arena.array(declarations),
                variable_declaration_count: declarations.count)
            configuration.error_record = call.record
            var made: OpaquePointer?
            try call.check(sxml_xpath_expression_create(allocator, &configuration, &made))
            return (made!, names)
        }
    }

    func evaluate(_ expression: OpaquePointer, names: [sxml_name_identifier], context: sxml_sequence?,
                  values: [sxml_sequence?]) throws -> sxml_sequence
    {
        try calling { call in
            var bindings: [sxml_variable_binding] = []
            for (name, value) in zip(names, values) {
                if let value {
                    bindings.append(sxml_variable_binding(variable_name: name, value: value))
                }
            }
            var request = sxml_xpath_evaluation_request()
            if let context {
                request.dynamic_context.has_context_value = true
                request.dynamic_context.context_value = context
            }
            request.dynamic_context.variable_bindings = sxml_variable_binding_view(
                variable_bindings: call.arena.array(bindings), variable_binding_count: bindings.count)
            request.error_record = call.record
            var result = sxml_sequence()
            try call.check(sxml_xpath_expression_evaluate(expression, &request, &result))
            return result
        }
    }

    // -------------------------------------------------------- Serialization

    func readSerializationParameters(
        _ call: CoreCall, _ options: sxml_sequence,
        _ parameters: UnsafeMutablePointer<sxml_serialization_parameters>
    ) -> sxml_status {
        var request = sxml_serialization_parameter_read_request(options: options, error_record: call.record)
        return sxml_serialization_parameter_reader_read(parameterReader, &request, parameters)
    }

    /// Serializes value with options (nil: adaptive) to output, or returns
    /// its bytes when output is nil.
    func serialize(_ value: sxml_sequence, options: sxml_sequence?, output: ChunkedOutput?) throws -> [UInt8] {
        try calling { call in
            let request = call.arena.pointer(to: sxml_serialization_request())
            request.pointee.value = value
            request.pointee.error_record = call.record
            request.pointee.serialization_parameters.serialization_method = SXML_SERIALIZATION_METHOD_ADAPTIVE
            if let options {
                try call.check(
                    readSerializationParameters(
                        call, options,
                        withUnsafeMutablePointer(to: &request.pointee.serialization_parameters) { $0 }))
            }
            return try writing(call, output) { stream in
                sxml_serialize_sequence(itemHeap, request, stream)
            }
        }
    }

    /// Runs body with an output stream: the output buffer's, whose bytes it
    /// returns, or one that writes output's chunks.
    func writing(_ call: CoreCall, _ output: ChunkedOutput?,
                 _ body: (sxml_output_stream) -> sxml_status) throws -> [UInt8]
    {
        guard let output else {
            sxml_output_buffer_clear(outputBuffer)
            try call.check(body(sxml_output_buffer_as_output_stream(outputBuffer)))
            return bytes(of: sxml_output_buffer_get_bytes(outputBuffer))
        }
        var coreStatus = body(stream(call) { try output.write($0) })
        if coreStatus == SXML_STATUS_OK {
            coreStatus = callback { try output.flush() }
        }
        try call.check(coreStatus)
        return []
    }

    /// An output stream that hands its bytes to write, for the call.
    func stream(_ call: CoreCall, _ write: @escaping (UnsafeBufferPointer<UInt8>) throws -> Void)
        -> sxml_output_stream
    {
        sxml_output_stream(
            state: call.state(CoreWriter(core: self, write: write)), operations: coreOutputStreamOperations)
    }

    /// A trace sink whose events become messages, for the call.
    func traceSink(_ call: CoreCall) -> (sxml_trace_sink, CoreTraceSink) {
        let sink = CoreTraceSink(core: self)
        return (sxml_trace_sink(state: call.state(sink), operations: coreTraceSinkOperations), sink)
    }
}
