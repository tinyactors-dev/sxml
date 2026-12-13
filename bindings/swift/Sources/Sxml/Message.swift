// Messages (D216, D238): the fn:trace, fn:message and xsl:message output
// a call on a query or stylesheet delivers after the call. Golden:
// bindings/javascript/src/index.ts (deliverMessages).

/// Trace output (XSLT 4.0, 23.1 and 23.2; F&O 4.0, fn:trace and
/// fn:message): an xsl:message or failed xsl:assert as the text method
/// writes it, fn:trace and fn:message by the adaptive method.
public struct Message: Sendable, Equatable {
    public let text: String
    /// xsl:message: its error code's local name (XTMM9000 by default);
    /// fn:trace and fn:message: the label.
    public let code: String
    /// xsl:message terminate="yes" and xsl:assert: the call then throws.
    public let isTerminating: Bool
    public let sourceName: String
    public let lineNumber: Int
    public let columnNumber: Int
}
