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

private func bundleText(_ view: sxml_byte_view) -> String {
    guard let pointer = view.bytes, view.byte_count > 0 else {
        return ""
    }
    return String(decoding: UnsafeBufferPointer(start: pointer, count: view.byte_count), as: UTF8.self)
}

private func bundleError(_ status: UInt32, _ description: String) -> SxmlError {
    let cases = Status.allCases
    let mapped = Int(status) < cases.count ? cases[Int(status)] : .malformedInput
    return SxmlError(
        status: mapped, codeNamespaceURI: "", codeLocalName: "", codePrefix: "",
        description: description, sourceName: "", lineNumber: 0, columnNumber: 0)
}

/// An immutable multi-language SXML application bundle opened from `.fast`.
/// Safe to read and mount concurrently across processors.
public final class SxmlBundle: @unchecked Sendable {
    public let info: SxmlBundleInfo
    public let entries: [SxmlBundleEntryInfo]
    internal var handle: OpaquePointer?
    private let uriIndex: [String: Int]

    internal init(handle: OpaquePointer) throws {
        self.handle = handle
        var rawInfo = sxml_host_bundle_info()
        let infoStatus = sxml_host_bundle_get_info(handle, &rawInfo)
        if infoStatus != SXML_STATUS_OK.rawValue {
            sxml_host_bundle_destroy(handle)
            self.handle = nil
            throw bundleError(infoStatus, "failed to read sxml bundle metadata")
        }
        let languages = ProgramLanguage.allCases
        let kinds = BundleEntryKind.allCases
        let encodings = BundleEntryEncoding.allCases
        let epLang = Int(rawInfo.entrypoint_language) < languages.count
            ? languages[Int(rawInfo.entrypoint_language)] : .none
        self.info = SxmlBundleInfo(
            name: bundleText(rawInfo.name),
            baseURI: bundleText(rawInfo.base_uri),
            entrypointURI: bundleText(rawInfo.entrypoint_uri),
            entrypointLanguage: epLang,
            requiredOptionalFeaturesMask: rawInfo.required_optional_features_mask,
            formatVersion: rawInfo.format_version,
            entryCount: Int(rawInfo.entry_count),
            isCompressed: rawInfo.is_compressed != 0)

        var parsedEntries: [SxmlBundleEntryInfo] = []
        parsedEntries.reserveCapacity(Int(rawInfo.entry_count))
        var indexMap: [String: Int] = [:]
        for index in 0 ..< Int(rawInfo.entry_count) {
            var rawEntry = sxml_host_bundle_entry_info()
            let entryStatus = sxml_host_bundle_get_entry(handle, UInt32(index), &rawEntry)
            if entryStatus != SXML_STATUS_OK.rawValue {
                sxml_host_bundle_destroy(handle)
                self.handle = nil
                throw bundleError(entryStatus, "failed to read sxml bundle entry metadata")
            }
            let kind = Int(rawEntry.kind) < kinds.count ? kinds[Int(rawEntry.kind)] : .none
            let encoding = Int(rawEntry.encoding) < encodings.count
                ? encodings[Int(rawEntry.encoding)] : .raw
            let uri = bundleText(rawEntry.uri)
            indexMap[uri] = index
            parsedEntries.append(SxmlBundleEntryInfo(
                path: bundleText(rawEntry.path),
                uri: uri,
                mediaType: bundleText(rawEntry.media_type),
                phase: bundleText(rawEntry.phase),
                kind: kind,
                encoding: encoding,
                byteCount: Int(rawEntry.byte_count),
                isLoaded: rawEntry.is_loaded != 0))
        }
        self.entries = parsedEntries
        self.uriIndex = indexMap
    }

    deinit {
        if let handle {
            sxml_host_bundle_destroy(handle)
        }
    }

    /// Looks up a logical URI and returns its zero-based entry index, or `nil` when absent.
    public func findURI(_ uri: String) -> Int? {
        uriIndex[uri]
    }

    /// Returns a copy of the loaded payload bytes for an entry index.
    public func readEntry(at index: Int) throws -> [UInt8] {
        guard let handle, index >= 0, index < entries.count else {
            throw bundleError(SXML_STATUS_INDEX_OUT_OF_RANGE.rawValue, "bundle entry out of range")
        }
        var view = sxml_byte_view(bytes: nil, byte_count: 0)
        let status = sxml_host_bundle_read_entry(handle, UInt32(index), &view)
        if status != SXML_STATUS_OK.rawValue {
            throw bundleError(status, "bundle entry payload is not loaded")
        }
        guard let pointer = view.bytes, view.byte_count > 0 else {
            return []
        }
        return Array(UnsafeBufferPointer(start: pointer, count: view.byte_count))
    }

    /// Returns a copy of the loaded payload bytes for a logical URI.
    public func readEntry(uri: String) throws -> [UInt8] {
        guard let index = uriIndex[uri] else {
            throw bundleError(SXML_STATUS_INDEX_OUT_OF_RANGE.rawValue, "bundle URI not found: \(uri)")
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
        var options = sxml_host_bundle_open_options(
            inspect_only: inspectOnly ? 1 : 0,
            maximum_uncompressed_byte_count: maximumUncompressedByteCount)
        var handle: OpaquePointer?
        let status: UInt32 = archive.withUnsafeBufferPointer { buffer in
            var view = sxml_byte_view(bytes: buffer.baseAddress, byte_count: buffer.count)
            return sxml_host_bundle_open(&view, &options, &handle)
        }
        guard status == SXML_STATUS_OK.rawValue, let opened = handle else {
            throw bundleError(status, "invalid or unsupported sxml bundle archive")
        }
        return try SxmlBundle(handle: opened)
    }
}

extension Processor {
    /// Mounts `bundle` as this processor's primary resource resolver, or unmounts when `nil`.
    public func mountBundle(_ bundle: SxmlBundle?) throws {
        try enter()
        let status = sxml_host_processor_mount_bundle(handle, bundle?.handle)
        if status != SXML_STATUS_OK.rawValue {
            throw failure()
        }
    }

    /// Mounts `bundle`, runs its entrypoint (or `entryURI`), and returns the resulting XDM `Value`.
    /// Supports XPath, XQuery, and XSLT entries; for Schematron, call `mountBundle` + `loadSchematron`.
    public func runBundle(_ bundle: SxmlBundle, entryURI: String? = nil,
                          context: (any XdmInput)? = nil,
                          variables: [String: (any XdmInput)?] = [:]) throws -> Value
    {
        let targetURI = entryURI ?? bundle.info.entrypointURI
        guard !targetURI.isEmpty else {
            throw bundleError(SXML_STATUS_INVALID_ARGUMENT.rawValue,
                              "bundle has no entrypoint URI; pass entryURI")
        }
        guard let index = bundle.findURI(targetURI) else {
            throw bundleError(SXML_STATUS_INDEX_OUT_OF_RANGE.rawValue,
                              "bundle URI not found: \(targetURI)")
        }
        let entry = bundle.entries[index]
        let payload = try bundle.readEntry(at: index)
        let language: ProgramLanguage
        if entryURI == nil && bundle.info.entrypointLanguage != .none {
            language = bundle.info.entrypointLanguage
        } else {
            switch entry.kind {
            case .xpath: language = .xpath
            case .xquery: language = .xquery
            case .xslt: language = .xslt
            case .schematron: language = .schematron
            default: language = .none
            }
        }

        try mountBundle(bundle)
        defer { try? mountBundle(nil) }

        switch language {
        case .xquery:
            let query: XQuery =
                entry.encoding == .sxmlc
                ? try loadQuery(payload)
                : try compileQuery(String(decoding: payload, as: UTF8.self), baseURI: entry.uri)
            return try query.evaluate(context: context, variables: variables)
        case .xpath:
            let expression: XPathExpression =
                entry.encoding == .sxmlc
                ? try loadExpression(payload)
                : try compile(String(decoding: payload, as: UTF8.self), baseURI: entry.uri)
            return try expression.evaluate(context: context, variables: variables)
        case .xslt:
            let sheet: Stylesheet =
                entry.encoding == .sxmlc
                ? try loadStylesheet(payload)
                : try compileStylesheet(payload, baseURI: entry.uri)
            let transformed = try sheet.transform(
                source: context, parameters: variables, delivery: .raw)
            if let value = transformed.value {
                return value
            }
            return try value([] as [(any XdmInput)?])
        case .schematron:
            throw bundleError(
                SXML_STATUS_INVALID_ARGUMENT.rawValue,
                "Schematron bundle entries return a validation report; use mountBundle + loadSchematron")
        case .none:
            throw bundleError(
                SXML_STATUS_INVALID_ARGUMENT.rawValue,
                "bundle entry '\(targetURI)' is not a runnable XPath, XQuery, or XSLT program")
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
        let nameBytes = Array(request.name.utf8)
        let baseURIBytes = Array(request.baseURI.utf8)
        let entrypointBytes = Array(request.entrypointURI.utf8)

        let pathArrays = request.entries.map { Array($0.path.utf8) }
        let uriArrays = request.entries.map { Array($0.uri.utf8) }
        let mediaArrays = request.entries.map { Array($0.mediaType.utf8) }
        let phaseArrays = request.entries.map { Array($0.phase.utf8) }
        let contentArrays = request.entries.map { $0.content }

        let kinds = BundleEntryKind.allCases
        let encodings = BundleEntryEncoding.allCases
        let languages = ProgramLanguage.allCases

        var pinnedBuffers: [UnsafeMutableBufferPointer<UInt8>] = []
        func pin(_ bytes: [UInt8]) -> sxml_byte_view {
            if bytes.isEmpty {
                return sxml_byte_view(bytes: nil, byte_count: 0)
            }
            let buf = UnsafeMutableBufferPointer<UInt8>.allocate(capacity: bytes.count)
            _ = buf.initialize(from: bytes)
            pinnedBuffers.append(buf)
            return sxml_byte_view(bytes: UnsafePointer(buf.baseAddress), byte_count: bytes.count)
        }
        defer {
            for buf in pinnedBuffers {
                buf.deallocate()
            }
        }

        var cEntries: [sxml_host_bundle_write_entry] = []
        cEntries.reserveCapacity(request.entries.count)
        for index in 0 ..< request.entries.count {
            let item = request.entries[index]
            let kindValue = UInt32(kinds.firstIndex(of: item.kind) ?? 0)
            let encodingValue = UInt32(encodings.firstIndex(of: item.encoding) ?? 0)
            cEntries.append(sxml_host_bundle_write_entry(
                path: pin(pathArrays[index]),
                uri: pin(uriArrays[index]),
                media_type: pin(mediaArrays[index]),
                phase: pin(phaseArrays[index]),
                kind: kindValue,
                encoding: encodingValue,
                content: pin(contentArrays[index])))
        }

        let epLangValue = UInt32(languages.firstIndex(of: request.entrypointLanguage) ?? 0)
        let nameView = pin(nameBytes)
        let baseURIView = pin(baseURIBytes)
        let epView = pin(entrypointBytes)

        let status: UInt32 = cEntries.withUnsafeBufferPointer { entryBuffer in
            var cRequest = sxml_host_bundle_write_request(
                compression: request.compression.rawValue,
                name: nameView,
                base_uri: baseURIView,
                entrypoint_uri: epView,
                entrypoint_language: epLangValue,
                entries: entryBuffer.baseAddress,
                entry_count: entryBuffer.count)
            return sxml_host_bundle_write(handle, &cRequest)
        }
        if status != SXML_STATUS_OK.rawValue {
            throw failure()
        }
        return outputBytes()
    }
}
