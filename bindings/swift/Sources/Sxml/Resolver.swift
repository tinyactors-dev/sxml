// Resources (include/sxml/processor.h, "Resource resolver"; D238): what
// a resolver is asked for and what it answers. ResourceKind is generated
// in Generated.swift from bindings/host/api.xml.
import Foundation

public struct ResourceRequest: Sendable, Equatable {
    public let kind: ResourceKind
    /// The URI as the expression wrote it, such as fn:doc's argument.
    public let uriReference: String
    /// uriReference resolved against the static base URI; "" when that is
    /// absent and uriReference is relative.
    public let absoluteURI: String

    public init(kind: ResourceKind, uriReference: String, absoluteURI: String) {
        self.kind = kind
        self.uriReference = uriReference
        self.absoluteURI = absoluteURI
    }
}

/// A resolver's answer: the resource's text (UTF-8) or bytes, or its bytes
/// a part at a time (`ChunkSource`; `Resource.stream(_:)` for an
/// `InputStream`).
public enum Resource {
    case text(String)
    case bytes([UInt8])
    case chunks(ChunkSource)
}

/// Answers fn:doc, fn:unparsed-text and the other resource functions:
/// the resource, or nil when it is not available (FODC0002 for fn:doc).
/// Called synchronously during a call on the processor; it must not use
/// that processor (`SxmlUsageError.resolverUsesProcessor`), and so must not
/// capture it strongly either (a cycle). An error it throws stops the call,
/// which rethrows that error.
public typealias Resolver = (ResourceRequest) throws -> Resource?

/// The DUCET (allkeys.txt of the Unicode Collation Algorithm 16.0.0) that
/// the uca-collation feature reads (D213), served when the processor's
/// resolver has no answer for `.collationData`: a resolver's own answer
/// comes first.
public enum CollationData: Sendable, Equatable {
    /// The copy the package ships, a SwiftPM resource of module Sxml
    /// (`Bundle.module`), read when a UCA collation is first used.
    case bundled
    /// None: UCA collation URIs use sxml's fallback (fallback=no is
    /// FOCH0002).
    case none
    /// Another copy of allkeys.txt.
    case bytes([UInt8])

    /// The bytes this choice serves.
    var servedBytes: [UInt8]? {
        switch self {
        case .bundled:
            return bundledCollationData
        case .none:
            return nil
        case .bytes(let bytes):
            return bytes
        }
    }
}

/// The package's DUCET, read from its resource bundle once per process,
/// when first asked for; nil when the bundle has no copy.
private let bundledCollationData: [UInt8]? = {
    guard let url = Bundle.module.url(forResource: "allkeys", withExtension: "txt"),
        let data = try? Data(contentsOf: url)
    else {
        return nil
    }
    return [UInt8](data)
}()

/// The URI the uca-collation feature asks for its DUCET by.
let ducetURI = "http://www.unicode.org/Public/UCA/16.0.0/allkeys.txt"
