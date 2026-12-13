import * as C from './core-types.ts';
import { type ChunkedOutput, type CoreCall, type CoreMessage, type CoreOwned, type CoreProcessor, type CoreValue } from './core-processor.ts';
/** A compiled query and whether its body is an updating expression. */
export declare class CoreQuery implements CoreOwned {
    readonly query: number;
    readonly isUpdating: boolean;
    private readonly core;
    constructor(core: CoreProcessor, query: number);
    release(): void;
}
/** What an updating query changed, or a document fn:put stores. */
export type CoreUpdate = {
    kind: 'updated-tree';
    original: CoreValue;
    updated: CoreValue;
} | {
    kind: 'put-document';
    uri: string;
    node: CoreValue;
    parameters: CoreValue | undefined;
};
/** Compiles an XQuery 4.0 main module with namespaces added to the
 *  predeclared prefixes and those of the processor's features. */
export declare function compileQuery(core: CoreProcessor, query: string, namespaces: Readonly<Record<string, string>> | undefined, baseUri: string): CoreQuery;
/**
 * Evaluates query; adds to messages each trace event and to updates each
 * tree an updating query changed and, when acceptsPutDocuments, each
 * document fn:put stores (without, fn:put raises FOUP0002), also when it
 * fails.
 */
export declare function evaluateQuery(core: CoreProcessor, query: CoreQuery, context: C.Sequence | undefined, variables: Iterable<[string, C.Sequence]>, acceptsPutDocuments: boolean, messages: CoreMessage[], updates: CoreUpdate[]): CoreValue;
/** Serializes value with the parameters of query's output declarations,
 *  as CoreProcessor.serialize does. */
export declare function serializeQueryOutput(core: CoreProcessor, query: CoreQuery, value: C.Sequence, output: ChunkedOutput | undefined): Uint8Array;
export declare class CoreStylesheet implements CoreOwned {
    readonly stylesheet: number;
    private readonly core;
    constructor(core: CoreProcessor, stylesheet: number);
    release(): void;
}
/** Compiles a stylesheet whose principal module is text, with its static
 *  parameters (XSLT 4.0, 9.6); every compile error goes to reports, its
 *  code with its prefix (err:XPST0003). */
export declare function compileStylesheet(core: CoreProcessor, text: string | Uint8Array, baseUri: string, parameters: Iterable<[string, C.Sequence]>, reports: CoreSchemaReport[]): CoreStylesheet;
/** What one transformation reads, as sequences of its processor. */
export interface CoreTransformInputs {
    context: C.Sequence | undefined;
    selection: C.Sequence | undefined;
    stylesheetParameters: Iterable<[string, C.Sequence]>;
    templateParameters: Iterable<[string, C.Sequence]>;
    tunnelParameters: Iterable<[string, C.Sequence]>;
    arguments: readonly C.Sequence[];
    modeName: string | undefined;
    templateName: string | undefined;
    functionName: string | undefined;
    baseOutputUri: string;
    /** Replace the unnamed output definition's serialization parameters,
     *  method included, as sxml transform's --method replaces its method. */
    serializationOptions: C.Sequence | undefined;
    invocationKind: number;
    delivery: number;
    resultDocumentDelivery: number;
    selectsUnnamedMode: boolean;
    streamedSourceUri: string | undefined;
    /** Serialized result documents go to the output between their opened
     *  and closed events (D294); otherwise the collector keeps them. */
    writesDocuments: boolean;
}
/** A result document the collector kept: its URI, and its bytes as text
 *  or its value. */
export interface CoreResultDocument {
    uri: string;
    text: string;
    value: CoreValue | undefined;
}
/**
 * Runs one transformation and returns the principal result and its bytes
 * (none when they go to output, or are not serialized). Adds to messages
 * each trace event and to documents each result document the collector
 * kept, also when it fails: those completed before the failure.
 */
export declare function transform(core: CoreProcessor, stylesheet: CoreStylesheet, inputs: CoreTransformInputs, output: ChunkedOutput | undefined, messages: CoreMessage[], documents: CoreResultDocument[]): [CoreValue, Uint8Array];
/** A report of a schema, stylesheet or Schematron compilation, or of a
 *  validation (schema.h, "report sink"). */
export interface CoreSchemaReport {
    code: string;
    description: string;
    sourceName: string;
    lineNumber: number;
    columnNumber: number;
}
export declare class CoreSchema implements CoreOwned {
    readonly schema: number;
    private readonly core;
    constructor(core: CoreProcessor, schema: number);
    release(): void;
}
/** A schema document: its text, or a URI the resolver delivers it for. */
export interface CoreSchemaDocument {
    text: string | Uint8Array | undefined;
    uri: string;
}
/** Compiles the schema documents (XSD 1.1 Part 1, 4.2, 4.3); every report
 *  goes to reports, and the first is also the failure. */
export declare function compileSchema(core: CoreProcessor, documents: readonly CoreSchemaDocument[], baseUri: string, reports: CoreSchemaReport[]): CoreSchema;
/** One validation: a document or element node, or XML text with its
 *  document URI; type a type of the schema to validate the root against. */
export interface CoreValidation {
    node: C.Sequence | undefined;
    text: string | Uint8Array | undefined;
    documentUri: string;
    mode: number;
    type: string | undefined;
}
/**
 * Validates validation's node or text and returns the validity and, unless
 * invalid, the validated copy (Part 1, 5.2; XDM 4.0, 3.3: annotated).
 * Every report goes to reports. Throws when validation failed: text that
 * is not well-formed, a node of another kind, a type the schema does not
 * have, a limit, out of memory.
 *
 * It makes the arena tree the validated copy goes to and the validator
 * that feeds it, as sxml_schema_validate_node does, keeping the validator
 * for its outcome (valid, invalid or not known; Part 1, 3.3.5.1), which
 * that function does not give.
 */
export declare function validate(core: CoreProcessor, schema: CoreSchema, validation: CoreValidation, reports: CoreSchemaReport[]): [number, CoreValue | undefined];
/** The node of the first item of sequence; undefined when it has none or
 *  it is not a node. */
export declare function firstNode(core: CoreProcessor, call: CoreCall, sequence: C.Sequence): C.NodeReference | undefined;
export declare class CoreSchematron implements CoreOwned {
    readonly schematron: number;
    private readonly core;
    constructor(core: CoreProcessor, schematron: number);
    release(): void;
    /** The schema's title, schemaVersion, schematronEdition, queryBinding
     *  and the phase compiled. */
    describe(): {
        title: string;
        schemaVersion: string;
        schematronEdition: string;
        queryBinding: string;
        phase: string;
    };
}
/** Compiles a Schematron schema from text, or the document the resolver
 *  delivers for uri without text; every compile error goes to reports, its
 *  code with its prefix (schematron:syntax, err:XPST0003). */
export declare function compileSchematron(core: CoreProcessor, text: string | Uint8Array | undefined, uri: string, baseUri: string, phase: string, parameters: readonly [string, string][], reports: CoreSchemaReport[]): CoreSchematron;
/** A failed assert, a successful report, or a rule that fired. */
export interface CoreSchematronFinding {
    kind: 'failed-assert' | 'successful-report' | 'fired-rule';
    id: string;
    role: string;
    flag: string;
    severity: string;
    message: string;
    patternId: string;
    test: string;
    path: string;
    sourceName: string;
    document: string;
    schemaSourceName: string;
    isError: boolean;
    lineNumber: number;
    columnNumber: number;
    schemaLineNumber: number;
    schemaColumnNumber: number;
    diagnostics: {
        id: string;
        language: string;
        text: string;
    }[];
    properties: {
        id: string;
        role: string;
        scheme: string;
        text: string;
    }[];
}
/**
 * Validates node, or text parsed with the processor's location policy,
 * and returns every finding, whether the node is valid, the phase and,
 * with svrl, the reports as one SVRL document.
 */
export declare function validateSchematron(core: CoreProcessor, schematron: CoreSchematron, node: C.Sequence | undefined, text: string | Uint8Array | undefined, documentUri: string, firedRules: boolean, svrl: boolean): {
    findings: CoreSchematronFinding[];
    valid: boolean;
    phase: string;
    svrl?: string;
};
/** The EXI options of an encoding or a decoding, checked by the caller. */
export interface CoreExiOptions {
    alignment: number;
    preservesComments: boolean;
    preservesProcessingInstructions: boolean;
    preservesDtd: boolean;
    preservesPrefixes: boolean;
    preservesLexicalValues: boolean;
    isFragment: boolean;
    isStrict: boolean;
    allowsSelfContained: boolean;
    blockSize: number | undefined;
    valueMaxLength: number | undefined;
    valuePartitionCapacity: number | undefined;
    /** A compiled schema of the processor; 0 for the built-in grammars. */
    schema: number;
}
/** The header and Canonical EXI options of an encoding. */
export interface CoreExiEncoding {
    includesCookie: boolean;
    includesOptions: boolean;
    includesSchemaIdentifier: boolean;
    isCanonical: boolean;
    omitsOptionsDocument: boolean;
    usesUtcTime: boolean;
    /** NCNames in no namespace or Q{uri}local. */
    selfContainedElements: readonly string[];
}
/** Encodes value, one document or element node, as an EXI stream. */
export declare function encodeExi(core: CoreProcessor, value: C.Sequence, options: CoreExiOptions, encoding: CoreExiEncoding): Uint8Array;
/** Decodes an EXI stream into a new document; returns its document node. */
export declare function parseExi(core: CoreProcessor, data: Uint8Array, uri: string, options: CoreExiOptions): CoreValue;
