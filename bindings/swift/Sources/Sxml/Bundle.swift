// Multi-language SXML application bundles (include/sxml/bundle.h, docs/BUNDLES.md).
import Foundation
internal import CSxmlHost

/// Top-level metadata read from `fast.xml` inside a `.fast` bundle.
public struct SxmlBundleInfo: Sendable, Equatable {
    public let name: String
    public let baseURI: String
    public let entrypointURI: String
    public let entrypointLanguage: ProgramLanguage
    public let requiredOptionalFeaturesMask: UInt32
    public let formatVersion: UInt32
    public let entryCount: Int
    public let isCompressed: Bool
}

/// Metadata for one entry inside an SXML application bundle.
public struct SxmlBundleEntryInfo: Sendable, Equatable {
    public let path: String
    public let uri: String
    public let mediaType: String
    public let phase: String
    public let kind: BundleEntryKind
    public let encoding: BundleEntryEncoding
    public let byteCount: Int
    public let isLoaded: Bool
}

/// One entry to package when writing an SXML application bundle.
public struct SxmlBundleWriteEntry: Sendable {
    public var path: String
    public var uri: String
    public var kind: BundleEntryKind
    public var encoding: BundleEntryEncoding
    public var mediaType: String
    public var phase: String
    public var content: [UInt8]

    public init(path: String, uri: String, kind: BundleEntryKind,
                encoding: BundleEntryEncoding = .raw, mediaType: String = "",
                phase: String = "", content: [UInt8])
    {
        self.path = path
        self.uri = uri
        self.kind = kind
        self.encoding = encoding
        self.mediaType = mediaType
        self.phase = phase
        self.content = content
    }

    public init(path: String, uri: String, kind: BundleEntryKind,
                encoding: BundleEntryEncoding = .raw, mediaType: String = "",
                phase: String = "", text: String)
    {
        self.init(path: path, uri: uri, kind: kind, encoding: encoding, mediaType: mediaType,
                  phase: phase, content: Array(text.utf8))
    }
}

/// Request to write a `.fast` SXML application bundle.
public struct SxmlBundleWriteRequest: Sendable {
    public var compression: BundleCompression
    public var name: String
    public var baseURI: String
    public var entrypointURI: String
    public var entrypointLanguage: ProgramLanguage
    public var entries: [SxmlBundleWriteEntry]

    public init(compression: BundleCompression = .gzip, name: String = "", baseURI: String = "",
                entrypointURI: String = "", entrypointLanguage: ProgramLanguage = .none,
                entries: [SxmlBundleWriteEntry])
    {
        self.compression = compression
        self.name = name
        self.baseURI = baseURI
        self.entrypointURI = entrypointURI
        self.entrypointLanguage = entrypointLanguage
        self.entries = entries
    }
}

private func bundleError(_ coreStatus: sxml_status, _ description: String) -> SxmlError {
    SxmlError(
        status: Status(core: coreStatus), codeNamespaceURI: "", codeLocalName: "", codePrefix: "",
        description: description, sourceName: "", lineNumber: 0, columnNumber: 0)
}

public final class SxmlBundle: @unchecked Sendable {
    public let info: SxmlBundleInfo
    public let entries: [SxmlBundleEntryInfo]
    let handle: OpaquePointer
    /// The archive's bytes, which an uncompressed bundle borrows.
    private let archive: UnsafeMutableRawPointer?
    private let uriIndex: [String: Int]

    /// Takes over handle (and archive, freed with it); destroys them when
    /// the metadata cannot be read.
    init(handle: OpaquePointer, archive: UnsafeMutableRawPointer?) throws {
        func fail(_ coreStatus: sxml_status, _ description: String) -> SxmlError {
            sxml_bundle_destroy(handle)
            free(archive)
            return bundleError(coreStatus, description)
        }
        var rawInfo = sxml_bundle_info()
        let infoStatus = sxml_bundle_get_info(handle, &rawInfo)
        if infoStatus != SXML_STATUS_OK {
            throw fail(infoStatus, "failed to read sxml bundle metadata")
        }
        let languages = ProgramLanguage.allCases
        let kinds = BundleEntryKind.allCases
        let encodings = BundleEntryEncoding.allCases
        let languageIndex = Int(rawInfo.entrypoint_language.rawValue)
        var parsedEntries: [SxmlBundleEntryInfo] = []
        parsedEntries.reserveCapacity(rawInfo.entry_count)
        var indexMap: [String: Int] = [:]
        for index in 0..<rawInfo.entry_count {
            var rawEntry = sxml_bundle_entry_info()
            let entryStatus = sxml_bundle_get_entry(handle, index, &rawEntry)
            if entryStatus != SXML_STATUS_OK {
                throw fail(entryStatus, "failed to read sxml bundle entry metadata")
            }
            let kindIndex = Int(rawEntry.kind.rawValue)
            let encodingIndex = Int(rawEntry.encoding.rawValue)
            let uri = text(of: rawEntry.uri)
            indexMap[uri] = index
            parsedEntries.append(SxmlBundleEntryInfo(
                path: text(of: rawEntry.path),
                uri: uri,
                mediaType: text(of: rawEntry.media_type),
                phase: text(of: rawEntry.phase),
                kind: kindIndex < kinds.count ? kinds[kindIndex] : .none,
                encoding: encodingIndex < encodings.count ? encodings[encodingIndex] : .raw,
                byteCount: rawEntry.byte_count,
                isLoaded: rawEntry.is_loaded != 0))
        }
        self.handle = handle
        self.archive = archive
        self.info = SxmlBundleInfo(
            name: text(of: rawInfo.name),
            baseURI: text(of: rawInfo.base_uri),
            entrypointURI: text(of: rawInfo.entrypoint_uri),
            entrypointLanguage: languageIndex < languages.count ? languages[languageIndex] : .none,
            requiredOptionalFeaturesMask: rawInfo.required_optional_features_mask,
            formatVersion: rawInfo.format_version,
            entryCount: rawInfo.entry_count,
            isCompressed: rawInfo.is_compressed != 0)
        self.entries = parsedEntries
        self.uriIndex = indexMap
    }

    deinit {
        sxml_bundle_destroy(handle)
        free(archive)
    }

    /// Looks up a logical URI and returns its zero-based entry index, or `nil` when absent.
    public func findURI(_ uri: String) -> Int? {
        uriIndex[uri]
    }

    /// Returns a copy of the loaded payload bytes for an entry index.
    public func readEntry(at index: Int) throws -> [UInt8] {
        guard index >= 0, index < entries.count else {
            throw bundleError(SXML_STATUS_INDEX_OUT_OF_RANGE, "bundle entry out of range")
        }
        var view = sxml_byte_view()
        let coreStatus = sxml_bundle_read_entry(handle, index, &view)
        if coreStatus != SXML_STATUS_OK {
            throw bundleError(coreStatus, "bundle entry payload is not loaded")
        }
        return bytes(of: view)
    }

    /// Returns a copy of the loaded payload bytes for a logical URI.
    public func readEntry(uri: String) throws -> [UInt8] {
        guard let index = uriIndex[uri] else {
            throw bundleError(SXML_STATUS_INDEX_OUT_OF_RANGE, "bundle URI not found: \(uri)")
        }
        return try readEntry(at: index)
    }
}

extension Sxml {
    /// Reads only `fast.xml` from a `.fast` bundle without loading payloads.
    public static func inspectBundle(_ archive: [UInt8]) throws -> SxmlBundle {
        try openBundleInternal(archive, inspectOnly: true, maximumUncompressedByteCount: 0)
    }

    /// Opens a `.fast` SXML application bundle.
    public static func openBundle(_ archive: [UInt8],
                                  maximumUncompressedByteCount: UInt32 = 0) throws -> SxmlBundle
    {
        try openBundleInternal(archive, inspectOnly: false,
                               maximumUncompressedByteCount: maximumUncompressedByteCount)
    }

    private static func openBundleInternal(_ archive: [UInt8], inspectOnly: Bool,
                                           maximumUncompressedByteCount: UInt32) throws -> SxmlBundle
    {
        let isGzip = archive.count >= 2 && archive[0] == 0x1F && archive[1] == 0x8B
        // An uncompressed bundle borrows the archive's bytes for its life.
        let kept: UnsafeMutableRawPointer? = !inspectOnly && !isGzip ? malloc(Swift.max(archive.count, 1)) : nil
        var handle: OpaquePointer?
        let coreStatus = archive.withUnsafeBytes { buffer in
            if let kept, let baseAddress = buffer.baseAddress {
                kept.copyMemory(from: baseAddress, byteCount: buffer.count)
            }
            var request = sxml_bundle_open_request()
            request.allocator = sxml_default_allocator()
            request.bytes = sxml_byte_view(
                bytes: (kept ?? UnsafeMutableRawPointer(mutating: buffer.baseAddress))?
                    .assumingMemoryBound(to: UInt8.self),
                byte_count: buffer.count)
            request.maximum_uncompressed_byte_count = Int(maximumUncompressedByteCount)
            return inspectOnly ? sxml_bundle_inspect(&request, &handle) : sxml_bundle_open(&request, &handle)
        }
        guard coreStatus == SXML_STATUS_OK, let opened = handle else {
            free(kept)
            throw bundleError(coreStatus, "invalid or unsupported sxml bundle archive")
        }
        return try SxmlBundle(handle: opened, archive: kept)
    }
}

extension Processor {
    /// Mounts `bundle` as this processor's primary resource resolver, or unmounts when `nil`.
    public func mountBundle(_ bundle: SxmlBundle?) throws {
        try enter()
        core.mount(bundle?.handle)
        mountedBundle = bundle
    }

    /// Temporarily mounts `bundle`, runs its entrypoint (or `entryURI`),
    /// restores any previously mounted bundle, and returns the resulting XDM
    /// `Value`. Supports XPath, XQuery, and XSLT entries; for Schematron,
    /// call `mountBundle` and `loadSchematron`.
    public func runBundle(_ bundle: SxmlBundle, entryURI: String? = nil,
                          context: (any XdmInput)? = nil,
                          variables: [String: (any XdmInput)?] = [:]) throws -> Value
    {
        try enter()
        let target = entryURI ?? ""
        let entry = target.isEmpty ? bundle.info.entrypointURI : target
        if entry.isEmpty {
            throw bundleError(SXML_STATUS_INVALID_ARGUMENT, "bundle has no entrypoint URI; pass entry_uri")
        }
        guard let index = bundle.findURI(entry) else {
            throw bundleError(SXML_STATUS_INDEX_OUT_OF_RANGE, "bundle entry URI not found")
        }
        if !bundle.entries[index].isLoaded {
            throw bundleError(SXML_STATUS_INVALID_ARGUMENT, "bundle entry payload is not loaded")
        }
        let previous = core.mountedBundle
        core.mount(bundle.handle)
        defer { core.mount(previous) }
        return try withExtendedLifetime(bundle) {
            var program = sxml_bundle_program()
            try core.calling { call in
                var request = sxml_bundle_program_request()
                request.processor = core.processor
                request.bundle = bundle.handle
                request.entry_uri = call.arena.view(target)
                request.error_record = call.record
                let coreStatus = sxml_bundle_program_create(core.allocator, &request, &program)
                if coreStatus == SXML_STATUS_INVALID_ARGUMENT {
                    throw bundleError(coreStatus, "bundle entry is not a runnable XPath, XQuery, or XSLT program")
                }
                try call.check(coreStatus)
            }
            defer { sxml_bundle_program_destroy(&program) }
            switch program.language {
            case SXML_PROGRAM_LANGUAGE_XPATH:
                let loaded = program.expression!
                program.expression = nil
                let expression = try core.calling { call in try expressionOf(call, loaded) }
                return try expression.evaluate(context: context, variables: variables)
            case SXML_PROGRAM_LANGUAGE_XQUERY:
                let query = XQuery(processor: self, handle: program.query!)
                program.query = nil
                return try query.evaluate(context: context, variables: variables)
            case SXML_PROGRAM_LANGUAGE_XSLT:
                let stylesheet = Stylesheet(processor: self, handle: program.stylesheet!)
                program.stylesheet = nil
                var made: [Value] = []
                let contextValue = try context.map { try input($0, made: &made) }
                let result = try withExtendedLifetime(made) {
                    try stylesheet.transform(
                        invocation: SXML_XSLT_INVOCATION_KIND_APPLY_TEMPLATES, source: contextValue,
                        initialMatchSelection: contextValue, parameters: variables, delivery: .raw,
                        resultDocumentDelivery: .raw)
                }
                return result.value!
            default:
                throw bundleError(
                    SXML_STATUS_INVALID_ARGUMENT,
                    "Schematron bundle entries return a validation report; use mountBundle and loadSchematron")
            }
        }
    }

    /// Opens raw `.fast` bytes and runs the bundle's entrypoint (or `entryURI`).
    public func runBundle(_ archive: [UInt8], entryURI: String? = nil,
                          context: (any XdmInput)? = nil,
                          variables: [String: (any XdmInput)?] = [:]) throws -> Value
    {
        let bundle = try Sxml.openBundle(archive)
        return try runBundle(bundle, entryURI: entryURI, context: context, variables: variables)
    }

    /// Packages entries into a `.fast` SXML application bundle.
    public func writeBundle(_ request: SxmlBundleWriteRequest) throws -> [UInt8] {
        try enter()
        let kinds = BundleEntryKind.allCases
        let encodings = BundleEntryEncoding.allCases
        let languages = ProgramLanguage.allCases
        return try core.calling { call in
            let entries = request.entries.map { entry in
                sxml_bundle_write_entry(
                    path: call.arena.view(entry.path),
                    uri: call.arena.view(entry.uri),
                    media_type: call.arena.view(entry.mediaType),
                    phase: call.arena.view(entry.phase),
                    kind: sxml_bundle_entry_kind(rawValue: UInt32(kinds.firstIndex(of: entry.kind) ?? 0)),
                    encoding: sxml_bundle_entry_encoding(
                        rawValue: UInt32(encodings.firstIndex(of: entry.encoding) ?? 0)),
                    content: call.arena.view(entry.content))
            }
            var writeRequest = sxml_bundle_write_request()
            writeRequest.allocator = core.allocator
            writeRequest.compression = sxml_bundle_compression(rawValue: request.compression.rawValue)
            writeRequest.name = call.arena.view(request.name)
            writeRequest.base_uri = call.arena.view(request.baseURI)
            writeRequest.entrypoint_uri = call.arena.view(request.entrypointURI)
            writeRequest.entrypoint_language = sxml_program_language(
                rawValue: UInt32(languages.firstIndex(of: request.entrypointLanguage) ?? 0))
            writeRequest.entries = UnsafePointer(call.arena.array(entries))
            writeRequest.entry_count = entries.count
            return try core.writing(call, nil) { stream in
                writeRequest.output_stream = stream
                return sxml_bundle_write(&writeRequest)
            }
        }
    }
}
