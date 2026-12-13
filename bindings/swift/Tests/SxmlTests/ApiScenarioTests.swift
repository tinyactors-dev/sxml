// Cross-language host API contract and scenario tests driven by
// bindings/host/api.json, plus Swift tests for EXI, Schematron,
// source location policies, and evaluation step limits.
import Foundation
import Testing
@testable import Sxml

private struct ApiSpec: Decodable {
    struct EnumEntry: Decodable {
        let name: String
        let label: String
        let value: Int
    }
    struct EnumDef: Decodable {
        let values: [EnumEntry]
    }
    struct DocInput: Decodable {
        let uri: String
        let text: String
    }
    struct ResourceInput: Decodable {
        let kind: String
        let uri: String
        let text: String
    }
    struct BundleEntryInput: Decodable {
        let path: String
        let uri: String
        let kind: String
        let encoding: String
        let text: String
    }
    struct Step: Decodable {
        let kind: String
        let text: String
        let baseUri: String?
        let mode: String?
        let alignment: String?
        let entrypointUri: String?
        let entrypointLanguage: String?
        let entryUri: String?
        let entries: [BundleEntryInput]?
    }
    struct Expect: Decodable {
        let status: String
        let code: String?
        let output: String?
        let validity: String?
        let valid: Bool?
    }
    struct Scenario: Decodable {
        let id: String
        let summary: String
        let expectedFailures: [String: String]?
        let features: [String]
        let documents: [DocInput]
        let resources: [ResourceInput]
        let step: Step
        let expect: Expect
    }
    let enums: [String: EnumDef]
    let scenarios: [Scenario]
}

private func loadApiSpec() throws -> ApiSpec {
    let url = repositoryRoot.appendingPathComponent("bindings/host/api.json")
    return try JSONDecoder().decode(ApiSpec.self, from: Data(contentsOf: url))
}

// The fields of api.json's scenarios this runner acts on. A scenario with any
// other field fails, so a field the runner would ignore cannot pass unseen.
private let handledFields: Set<String> = [
    "id", "summary", "features", "documents", "documents[].uri", "documents[].text",
    "resources", "resources[].kind", "resources[].uri", "resources[].text",
    "step", "step.kind", "step.text", "step.baseUri", "step.mode", "step.alignment",
    "step.entrypointUri", "step.entrypointLanguage", "step.entryUri", "step.entries",
    "step.entries[].path", "step.entries[].uri", "step.entries[].kind",
    "step.entries[].encoding", "step.entries[].text",
    "expect", "expect.status", "expect.code", "expect.output", "expect.validity", "expect.valid",
    "expectedFailures",
]

private func fieldsOf(_ value: Any, _ path: String) -> [String] {
    if let array = value as? [Any] { return array.flatMap { fieldsOf($0, path + "[]") } }
    guard let object = value as? [String: Any], path != "expectedFailures" else { return [] }
    return object.flatMap { key, child -> [String] in
        let field = path.isEmpty ? key : "\(path).\(key)"
        return [field] + fieldsOf(child, field)
    }
}

// A scenario of api.json with the fields this runner does not handle.
private struct SharedScenario: Sendable, CustomTestStringConvertible {
    let scenario: ApiSpec.Scenario
    let unhandled: [String]
    var testDescription: String { scenario.id }
}

private let sharedScenarios: [SharedScenario] = {
    let url = repositoryRoot.appendingPathComponent("bindings/host/api.json")
    guard let data = try? Data(contentsOf: url),
          let spec = try? JSONDecoder().decode(ApiSpec.self, from: data),
          let raw = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any],
          let rawScenarios = raw["scenarios"] as? [Any]
    else { return [] }
    return zip(spec.scenarios, rawScenarios).map { scenario, raw in
        SharedScenario(
            scenario: scenario,
            unhandled: Set(fieldsOf(raw, "")).subtracting(handledFields).sorted())
    }
}()

@Suite("host API contract and scenarios")
struct ApiScenarioTests {
    @Test("ResourceKind matches every sxml_resource_kind in api.json")
    func resourceKindsMatchSpec() throws {
        let spec = try loadApiSpec()
        let expected = try #require(spec.enums["sxml_resource_kind"]?.values.map(\.label))
        #expect(ResourceKind.allCases.map(\.rawValue) == expected)
        #expect(ResourceKind.allCases.contains(.fullTextStopWords))
        #expect(ResourceKind.allCases.contains(.fullTextThesaurus))
        #expect(ResourceKind.allCases.contains(.exiSchema))
    }

    @Test("loads the shared scenarios of bindings/host/api.json")
    func loadsSharedScenarios() {
        #expect(sharedScenarios.count >= 13)
    }

    // A scenario api.xml marks as failing in Swift must fail: withKnownIssue
    // records an issue when none occurs.
    @Test("executes a shared scenario of bindings/host/api.json", arguments: sharedScenarios)
    fileprivate func executesSharedScenario(_ shared: SharedScenario) throws {
        guard let reason = shared.scenario.expectedFailures?["swift"] else {
            try run(shared)
            return
        }
        withKnownIssue(Comment(rawValue:
            "expected failure (\(reason)); when it passes, remove its <expected-failure binding=\"swift\"> from bindings/host/api.xml"
        )) {
            try run(shared)
        }
    }

    private func run(_ shared: SharedScenario) throws {
        let scenario = shared.scenario
        if !shared.unhandled.isEmpty {
            Issue.record("the runner does not handle \(shared.unhandled.joined(separator: ", "))")
            return
        }
        do {
            var resourceMap: [String: String] = [:]
            for res in scenario.resources {
                resourceMap["\(res.kind)\0\(res.uri)"] = res.text
            }
            let features: Set<String>? = scenario.features.isEmpty ? nil : Set(scenario.features)
            let processor = try Processor(
                resolver: { request in
                    resourceMap["\(request.kind.rawValue)\0\(request.absoluteURI)"].map { .text($0) }
                },
                features: features)
            var leaked = -1
            processor.leakObserver = { leaked = $0 }

            let docs = try scenario.documents.map { try processor.parse($0.text, uri: $0.uri) }
            let context = docs.first
            let expectOk = scenario.expect.status == "SXML_STATUS_OK"

            func runStep() throws {
                switch scenario.step.kind {
                case "xpath":
                    let value = try processor.evaluate(scenario.step.text, context: context)
                    if let expected = scenario.expect.output {
                        #expect(try value.serialize(["method": "text"]) == expected,
                                "scenario \(scenario.id)")
                    }
                case "xquery":
                    let query = try processor.compileQuery(
                        scenario.step.text, baseURI: scenario.step.baseUri)
                    let value = try query.evaluate(context: context)
                    if let expected = scenario.expect.output {
                        #expect(try query.serialize(value) == expected, "scenario \(scenario.id)")
                    }
                case "transform":
                    let stylesheet = try processor.compileStylesheet(scenario.step.text)
                    let result = try stylesheet.transform(source: context)
                    if let expected = scenario.expect.output {
                        #expect(result.output == expected, "scenario \(scenario.id)")
                    }
                case "validate":
                    let schema = try processor.compileSchema(scenario.step.text)
                    let mode: ValidationMode = scenario.step.mode == "lax" ? .lax : .strict
                    let doc = try #require(context)
                    let result = try schema.validate(doc, mode: mode)
                    if let expected = scenario.expect.validity {
                        #expect(result.validity.rawValue == expected, "scenario \(scenario.id)")
                    }
                case "schematron":
                    let schematron = try processor.compileSchematron(scenario.step.text)
                    let doc = try #require(context)
                    let result = try schematron.validate(doc)
                    if let expected = scenario.expect.valid {
                        #expect(result.valid == expected, "scenario \(scenario.id)")
                    }
                case "exi-roundtrip":
                    let doc = try #require(context)
                    let alignment: ExiAlignment = switch scenario.step.alignment {
                    case "byte-alignment": .byteAlignment
                    case "pre-compression": .preCompression
                    case "compression": .compression
                    default: .bitPacked
                    }
                    let encoded = try processor.encodeExi(doc, options: ExiOptions(alignment: alignment))
                    let decoded = try processor.parseExi(encoded)
                    if let expected = scenario.expect.output {
                        let out = try decoded.serialize([
                            "method": "xml",
                            "omit-xml-declaration": true,
                        ])
                        #expect(out == expected, "scenario \(scenario.id)")
                    }
                case "bundle-run":
                    let entries = (scenario.step.entries ?? []).map { entry in
                        SxmlBundleWriteEntry(
                            path: entry.path,
                            uri: entry.uri,
                            kind: BundleEntryKind(rawValue: entry.kind) ?? .none,
                            encoding: BundleEntryEncoding(rawValue: entry.encoding) ?? .raw,
                            text: entry.text)
                    }
                    let archive = try processor.writeBundle(SxmlBundleWriteRequest(
                        entrypointURI: scenario.step.entrypointUri ?? "",
                        entrypointLanguage: ProgramLanguage(rawValue: scenario.step.entrypointLanguage ?? "none") ?? .none,
                        entries: entries))
                    let value = try processor.runBundle(
                        archive, entryURI: scenario.step.entryUri, context: context)
                    if let expected = scenario.expect.output {
                        #expect(try value.serialize() == expected, "scenario \(scenario.id)")
                    }
                default:
                    Issue.record("unexpected scenario step kind \(scenario.step.kind)")
                }
            }

            if expectOk {
                try runStep()
            } else {
                do {
                    try runStep()
                    Issue.record("expected failure for scenario \(scenario.id)")
                } catch let error as SxmlError {
                    let expectedStatus = scenario.expect.status.replacingOccurrences(
                        of: "SXML_STATUS_", with: "")
                    #expect(error.status.name == expectedStatus, "scenario \(scenario.id)")
                    if let code = scenario.expect.code {
                        #expect(error.code == code, "scenario \(scenario.id)")
                    }
                }
            }
            _ = (docs, context, leaked)
        }
    }

    @Test("Schematron describes metadata, reports findings, and writes SVRL")
    func schematronMetadataAndSvrl() throws {
        let processor = try Processor(locations: .always)
        let schemaText = """
            <sch:schema xmlns:sch="http://purl.oclc.org/dsdl/schematron"
                        schemaVersion="1.2" queryBinding="xslt3">
              <sch:title>Invoice checks</sch:title>
              <sch:pattern id="totals">
                <sch:rule context="invoice">
                  <sch:assert test="xs:integer(@total) = sum(line/@amount)" id="sum-check">Total mismatch</sch:assert>
                </sch:rule>
              </sch:pattern>
            </sch:schema>
            """
        let sch = try processor.compileSchematron(schemaText)
        #expect(sch.title == "Invoice checks")
        #expect(sch.schemaVersion == "1.2")

        let bad = try sch.validate("<invoice total='10'><line amount='3'/></invoice>",
                                   uri: "urn:inv.xml", firedRules: true, svrl: true)
        #expect(!bad.valid)
        let failed = try #require(bad.findings.first { $0.kind == "failed-assert" })
        #expect(failed.id == "sum-check" && failed.isError && failed.message == "Total mismatch")
        #expect(failed.patternId == "totals" && failed.path == "/Q{}invoice[1]")
        #expect(bad.findings.contains { $0.kind == "fired-rule" && !$0.isError })
        #expect(bad.svrl?.contains("failed-assert") == true)
    }

    @Test("Processor stepLimit stops runaway evaluations with limitExceeded")
    func stepLimitEnforced() throws {
        let processor = try Processor(stepLimit: 50)
        do {
            _ = try processor.evaluate("for $i in 1 to 1000 return $i + 1")
            Issue.record("expected stepLimit to abort evaluation")
        } catch let error as SxmlError {
            #expect(error.status == .limitExceeded)
        }
    }

    @Test("Processor locations controls whether validation reports carry line numbers")
    func locationsPolicyRespected() throws {
        let schemaText = """
            <xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
              <xs:element name="root" type="xs:integer"/>
            </xs:schema>
            """
        let xml = "\n<root>bad</root>"
        let withLocations = try Processor(locations: .always)
        let withoutLocations = try Processor(locations: .never)

        let resWith = try withLocations.compileSchema(schemaText)
            .validate(withLocations.parse(xml, uri: "urn:loc.xml"))
        let resWithout = try withoutLocations.compileSchema(schemaText)
            .validate(withoutLocations.parse(xml, uri: "urn:loc.xml"))

        #expect(resWith.validity == .invalid)
        #expect(resWith.reports.first?.lineNumber == 2)
        #expect(resWithout.validity == .invalid)
        #expect(resWithout.reports.first?.lineNumber == 0)
    }
}
