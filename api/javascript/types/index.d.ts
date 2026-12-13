import { type BundleCompression, type BundleEntryEncoding, type BundleEntryKind, type ExiAlignment, type ProgramCodeFormat, type ProgramDisassemblyFormat, type ProgramLanguage, type ResourceKind, type ResultDelivery, type SourceLocationPolicy, type ValidationMode, type Validity } from './generated.ts';
import { type ChunkSource, type OutputSink } from './stream.ts';
export type { BundleCompression, BundleEntryEncoding, BundleEntryKind, ExiAlignment, ProgramCodeFormat, ProgramDisassemblyFormat, ProgramLanguage, ResourceKind, ResultDelivery, SourceLocationPolicy, ValidationMode, Validity, } from './generated.ts';
export { type ChunkSource, type NodeWritable, nodeStreamSink, type OutputSink, type OutputSinkObject, outputReadableStream, textSink, writableStreamSink, } from './stream.ts';
/** Where load() finds sxml.wasm: a URL or path, the bytes, a compiled
 *  module, or a fetch Response. */
export type WasmSource = string | URL | BufferSource | WebAssembly.Module | Response | PromiseLike<Response>;
export interface LoadOptions {
    /** Default: sxml.wasm next to this file, which has every language and
     *  every optional feature (Sxml.features). */
    wasm?: WasmSource;
    /** The DUCET for the uca-collation feature (D213), the
     *  text of allkeys.txt of the Unicode Collation Algorithm 16.0.0: a URL
     *  or path, or the bytes. Default: allkeys.txt next to this file, which
     *  the package ships; when that cannot be read, UCA collation URIs use
     *  sxml's fallback (and fallback=no is FOCH0002). false: none. A
     *  resolver's own answer for 'collation-data' comes first. */
    collationData?: string | URL | BufferSource | false;
}
/** What a resolver is asked for (include/sxml/processor.h, "Resource
 *  resolver"), generated from bindings/host/api.xml. */
export interface ResourceRequest {
    kind: ResourceKind;
    /** The URI as the expression wrote it, such as fn:doc's argument. */
    uriReference: string;
    /** uriReference resolved against the static base URI; '' when that is
     *  absent and uriReference is relative. */
    absoluteUri: string;
}
/** Answers fn:doc, fn:unparsed-text and the other resource functions: the
 *  resource's bytes or text, or null/undefined when it is not available
 *  (FODC0002 for fn:doc). Called synchronously, during an evaluation; it
 *  must not use the processor. An exception it throws stops the evaluation
 *  and is rethrown by the call that started it. An XML document may also
 *  be a ChunkSource, read a chunk at a time as it is parsed (D294). */
export type Resolver = (request: ResourceRequest) => string | Uint8Array | ChunkSource | null | undefined;
export interface ProcessorOptions {
    /** Default: nothing is available. */
    resolver?: Resolver;
    /** The optional features the processor may use, by name, each one of
     *  Sxml.features. Default: every feature of the module. Without a
     *  feature, sxml behaves as the specifications say a processor without
     *  it does. */
    features?: string[];
    /** tree-sitter languages for tree-sitter:parse beside the built-in ones,
     *  loaded with Sxml.loadCodeLanguage; one with a built-in language's
     *  name replaces it. Default: none. */
    codeLanguages?: CodeLanguage[];
    /** The size of the chunks an OutputSink receives, in bytes; default
     *  65,536 (D294). */
    outputChunkByteCount?: number;
    /** The most evaluation steps one evaluation may take before it stops
     *  with an error (the C processor limit maximum_evaluation_step_count):
     *  a whole number up to 2^53; default, and 0, sxml's 100,000,000, a few
     *  seconds of work. A streamed document grants 500 steps more for each
     *  element it reads, so long streams run within it (D295). */
    maximumEvaluationStepCount?: number;
    /** Which documents keep the line and column of each node, for
     *  fn:location and for errors that name a node (the C processor setting
     *  source_location_policy; D313, D318): 'automatic', the default, keeps
     *  them for a document parsed before any program is compiled and for
     *  the documents of a program that can ask (it calls fn:location, can
     *  look up functions or validates); 'always'; 'never'. They cost 32
     *  bytes a node. */
    locations?: SourceLocationPolicy;
    /** For tests: fail this allocation (counted from 1) with out of memory. */
    failingAllocationNumber?: number;
}
/** A tree-sitter language file to load (Sxml.loadCodeLanguage). */
export interface CodeLanguageOptions {
    /** The language file, as `tree-sitter build --wasm` writes it
     *  (tree-sitter-NAME.wasm): a URL or path, the bytes, a compiled
     *  module, or a fetch Response. */
    wasm: WasmSource;
    /** The language's name in tree-sitter:parse: ASCII letters, digits, '_',
     *  '-', '+' and '.'. Default: NAME of the file's tree_sitter_NAME
     *  function. */
    name?: string;
    /** The text of the grammar's queries/highlights.scm; default none, so
     *  no highlight attributes. */
    highlights?: string;
    /** The text of queries/locals.scm; default none. */
    locals?: string;
    /** The text of queries/injections.scm; default none. */
    injections?: string;
    /** tree-sitter.json's injection-regex, which other languages'
     *  injections match to mean this one; default: only its name. */
    injectionRegex?: string;
}
/** JSON-like data, converted to XDM as fn:parse-json converts its JSON text
 *  (objects are maps, arrays are arrays, numbers xs:double, null the empty
 *  sequence); a string is an xs:string. */
export type JsonData = string | number | boolean | null | JsonData[] | {
    [key: string]: JsonData;
};
/** A value to bind: one this processor made, or JSON-like data. */
export type Input = Value | JsonData;
export interface StaticOptions {
    /** Namespace bindings, prefix to URI; the prefix '' sets the default
     *  element namespace. Added to the predeclared prefixes (xs, fn, map,
     *  array, math, err, ...) and to those of the processor's features (bin
     *  with expath-binary), which they may rebind. */
    namespaces?: Record<string, string>;
    /** The static base URI, against which fn:doc resolves relative URIs. */
    baseUri?: string;
}
export interface CompileOptions extends StaticOptions {
    /** The external variables, as NCNames or Q{uri}local, each item()*. */
    variables?: string[];
}
export interface EvaluateOptions {
    /** The context value; absent means no focus (XPDY0002 when used). */
    context?: Input;
    /** Values of the declared variables; a missing one raises XPDY0002. */
    variables?: Record<string, Input>;
}
/** The serialization parameters of Serialization 4.0, as fn:serialize
 *  takes them: method ('xml', 'html', 'xhtml', 'text', 'json', 'adaptive',
 *  'csv'), indent, omit-xml-declaration, item-separator, ... Keys may be
 *  written in camelCase (omitXmlDeclaration); yes/no parameters take
 *  booleans. Without options, a value is written by the adaptive method. */
export type SerializationOptions = Record<string, JsonData>;
/** Trace output (XSLT 4.0, 23.1 and 23.2; F&O 4.0, fn:trace and
 *  fn:message): an xsl:message or failed xsl:assert as the text method
 *  writes it, fn:trace and fn:message by the adaptive method. */
export interface Message {
    text: string;
    /** xsl:message: its error code's local name (XTMM9000 by default);
     *  fn:trace and fn:message: the label. */
    code: string;
    /** xsl:message terminate="yes" and xsl:assert: the call then throws. */
    isTerminating: boolean;
    sourceName: string;
    lineNumber: number;
    columnNumber: number;
}
export interface QueryCompileOptions extends StaticOptions {
}
/** A tree an updating query changed (XQuery Update Facility 3.0,
 *  upd:applyUpdates): trees never change in sxml, so the update makes a
 *  new tree; putting it where the original was is the host's. */
export interface UpdatedTree {
    /** The root as the query read it: a document node you bound, or a
     *  parentless node. */
    original: Value;
    /** The root of the new tree with every change made. */
    updated: Value;
}
/** A document fn:put stores (XQUF 3.0, 6.1): writing it at uri is the
 *  host's. */
export interface PutDocument {
    /** fn:put's $uri resolved against the static base URI. */
    uri: string;
    node: Value;
    /** fn:put's $params, or undefined. */
    parameters: Value | undefined;
    /** The node serialized with parameters (method xml without). */
    serialize(): string;
    /** The same, written to sink a chunk at a time (D294). */
    serializeTo(sink: OutputSink): void;
}
/** Receives what an updating query changed, after the evaluation and in
 *  the order of each tree's first update; documents fn:put stores come
 *  last. Without putDocument, fn:put raises FOUP0002. */
export interface UpdateSink {
    updatedTree?(tree: UpdatedTree): void;
    putDocument?(document: PutDocument): void;
}
export interface QueryEvaluateOptions {
    /** The initial context value; absent means none (XPDY0002 when the
     *  query needs it). */
    context?: Input;
    /** The external variables the prolog declares (XQuery 4.0, 5.16), by
     *  NCName or Q{uri}local; names it does not declare are ignored, and a
     *  declared one without a value takes its default. */
    variables?: Record<string, Input>;
    /** For an updating query: receives the changed trees. Without it, its
     *  values are disposed at once. */
    updates?: UpdateSink;
    /** Receives fn:trace and fn:message output, after the evaluation (also
     *  when it throws). */
    messages?: (message: Message) => void;
}
export interface StylesheetCompileOptions {
    /** The principal module's URI, against which xsl:include, xsl:import
     *  and fn:doc resolve. */
    baseUri?: string;
    /** Static parameters (XSLT 4.0, 9.6), by NCName or Q{uri}local. */
    staticParameters?: Record<string, Input>;
}
/** How a result reaches you (XSLT 4.0, 2.4.6): 'serialized' as a string,
 *  'raw' as the value the stylesheet made, 'tree' as one document node.
 *  Exported from ./generated.ts. */
export interface TransformOptions {
    /** The global context item (XSLT 4.0, 2.4.2): its document is the
     *  default initial match selection. */
    source?: Input;
    /** The initial match selection, when it is not the source. */
    initialMatchSelection?: Input;
    /** The initial mode, by NCName or Q{uri}local; '#unnamed' is the unnamed
     *  mode. Default: the stylesheet's default mode. */
    initialMode?: string;
    /** Calls this named template instead of applying templates (2.4.4).
     *  Without source and initialMatchSelection, xsl:initial-template is
     *  called. */
    initialTemplate?: string;
    /** Calls this stylesheet function with args instead (2.4.5). */
    initialFunction?: string;
    args?: Input[];
    /** The stylesheet parameters. */
    parameters?: Record<string, Input>;
    /** Parameters of the initial template or of the template rules. */
    templateParameters?: Record<string, Input>;
    tunnelParameters?: Record<string, Input>;
    /** Against which relative hrefs of xsl:result-document resolve. */
    baseOutputUri?: string;
    /** The principal result's delivery; default 'serialized', by the
     *  stylesheet's unnamed xsl:output. */
    delivery?: ResultDelivery;
    /** The result documents' delivery; default 'serialized'. */
    resultDocumentDelivery?: ResultDelivery;
    /** Serialization parameters replacing the unnamed xsl:output's, as
     *  fn:serialize takes them. */
    serialization?: SerializationOptions;
    /** Receives xsl:message and xsl:assert output, after the
     *  transformation (also when it throws). */
    messages?: (message: Message) => void;
    /** With delivery 'serialized': receives the principal result a chunk at
     *  a time as it is serialized, instead of TransformResult.output (D294). */
    output?: OutputSink;
    /** With resultDocumentDelivery 'serialized': chooses the sink of each
     *  result document by its URI, as it begins; undefined gathers it as
     *  ResultDocument.output. A document whose transformation fails while it
     *  is open is aborted. Documents with a sink are not in
     *  TransformResult.resultDocuments. */
    resultDocumentOutput?: (uri: string) => OutputSink | undefined;
    /** The absolute URI of a principal source to stream (XSLT 4.0, 2.4.3;
     *  D228): the resolver is asked for it (kind 'xml-document') and may
     *  answer with a ChunkSource. When the initial mode is streamable, its
     *  nodes are read as they are parsed and never held whole; otherwise it
     *  is built first. Applies templates; not with source or
     *  initialMatchSelection. */
    streamedSource?: string;
}
/** A secondary result: what one xsl:result-document made (26.2). */
export interface ResultDocument {
    /** Its href resolved against the base output URI. */
    uri: string;
    /** 'serialized': the text. */
    output: string | undefined;
    /** 'raw' and 'tree': the value. */
    value: Value | undefined;
}
export interface TransformResult {
    /** The principal result serialized ('serialized'). */
    output: string | undefined;
    /** The principal result as a value ('raw', 'tree'). */
    value: Value | undefined;
    /** In the order they completed. */
    resultDocuments: ResultDocument[];
}
/** A schema document: its text, with its URI, or only a URI, which the
 *  resolver is asked for (kind 'schema-document'). */
export interface SchemaDocument {
    text?: string | Uint8Array;
    uri?: string;
}
export interface SchemaCompileOptions {
    /** Against which relative URIs of documents given by URI resolve. */
    baseUri?: string;
}
/** One error of a compilation or validation (XSD 1.1 Part 1, appendix
 *  C): code is the constraint name, such as 'cvc-complex-type.2.4'. */
export interface SchemaReport {
    code: string;
    description: string;
    /** The schema document's URI, or the instance's. */
    sourceName: string;
    lineNumber: number;
    columnNumber: number;
}
export interface ValidateOptions {
    /** 'strict' (default): the root needs a global declaration; 'lax'. */
    mode?: ValidationMode;
    /** Validate the root against this type of the schema instead, by NCName
     *  or Q{uri}local. */
    type?: string;
    /** The document URI of text input. */
    uri?: string;
}
export interface ValidationResult {
    validity: Validity;
    /** Every error found, in order; empty when valid. */
    reports: SchemaReport[];
    /** Unless invalid: the validated copy, its elements and attributes
     *  annotated with their types (XDM 4.0, 3.3). */
    document: Value | undefined;
}
export interface SchematronCompileOptions {
    /** The phase: an id, '#ALL', '#ANY' (each validation takes the first
     *  phase whose when holds for the document) or '#DEFAULT' (the
     *  default: the schema's defaultPhase, else '#ALL'). */
    phase?: string;
    /** Against which a schema given by URI resolves. */
    baseUri?: string;
    /** Values of schema parameters by name: query fragments, each put in
     *  place of its param's value. */
    parameters?: Record<string, string>;
}
export interface SchematronValidateOptions {
    /** The document URI of text input. */
    uri?: string;
    /** Also list each rule that fires, as a finding of kind 'fired-rule'. */
    firedRules?: boolean;
    /** Also give the SVRL report (ISO/IEC 19757-3, annex D). */
    svrl?: boolean;
}
/** A diagnostic an assertion names, evaluated for the finding. */
export interface SchematronDiagnostic {
    id: string;
    language: string;
    text: string;
}
/** A property an assertion names, evaluated for the finding. */
export interface SchematronProperty {
    id: string;
    role: string;
    scheme: string;
    text: string;
}
/** A failed assert, a successful report, or (with firedRules) a rule that
 *  fired. Empty strings for attributes the assertion does not have. */
export interface SchematronFinding {
    kind: 'failed-assert' | 'successful-report' | 'fired-rule';
    id: string;
    role: string;
    flag: string;
    severity: string;
    /** An error finding: its severity is 'fatal' or 'error'; without one,
     *  its role or a flag is, or it has neither role nor flag. */
    isError: boolean;
    message: string;
    diagnostics: SchematronDiagnostic[];
    properties: SchematronProperty[];
    patternId: string;
    /** The test as compiled, placeholders replaced. */
    test: string;
    /** The subject node as fn:path gives it. */
    path: string;
    /** The node's place in the document (0 when the tree keeps none). */
    sourceName: string;
    /** The URI of the document the node is in: a subordinate document's for
     *  a pattern with documents, or one a rule read with doc(); else the
     *  validated document's (empty when it has none). lineNumber and
     *  columnNumber are of this document. */
    document: string;
    lineNumber: number;
    columnNumber: number;
    /** The assertion's place in the Schematron schema. */
    schemaSourceName: string;
    schemaLineNumber: number;
    schemaColumnNumber: number;
}
export interface SchematronResult {
    /** No error finding. */
    valid: boolean;
    /** The phase in force (under '#ANY', the one chosen). */
    phase: string;
    findings: SchematronFinding[];
    /** With options.svrl. */
    svrl?: string;
}
/** The EXI options of Processor.encodeExi and Processor.parseExi
 *  (Efficient XML Interchange 1.0, section 5.4). Every option left out has
 *  its EXI default: bit-packed, nothing preserved, not strict, a document,
 *  unbounded string tables, built-in grammars. In parseExi, a stream whose
 *  header carries its options is read with those instead. */
export interface ExiOptions {
    /** How events and values are laid out (EXI 1.0, 5.4 and 9): 'bit-packed'
     *  (default), 'byte-alignment', 'pre-compression' (values in channels,
     *  not compressed) or 'compression' (the channels compressed with
     *  DEFLATE). */
    alignment?: ExiAlignment;
    /** The fidelity options (EXI 1.0, 6.3): what the stream keeps besides
     *  elements, attributes and text. 'dtd' writes nothing from a tree,
     *  which has no document type declaration; without 'prefixes' a decoder
     *  names the prefixes ns0, ns1 and so on. */
    preserve?: ('comments' | 'pis' | 'dtd' | 'prefixes' | 'lexical-values')[];
    /** A fragment (EXI 1.0, 8.4.2): zero or more elements, comments and
     *  processing instructions, not a document. */
    fragment?: boolean;
    /** strict: schema-informed grammars without their undeclared
     *  productions; it means nothing with the built-in grammars. */
    strict?: boolean;
    /** selfContained: self-contained elements are allowed (EXI 1.0,
     *  8.5.4.4.1). */
    selfContained?: boolean;
    /** blockSize: the values per compression block (default 1,000,000). */
    blockSize?: number;
    /** valueMaxLength: the longest value the string tables keep (default
     *  unbounded). */
    valueMaxLength?: number;
    /** valuePartitionCapacity: how many values the global string table
     *  keeps (default unbounded). */
    valuePartitionCapacity?: number;
    /** encodeExi: the header starts with the EXI cookie '$EXI' (EXI 1.0,
     *  5.1). */
    includeCookie?: boolean;
    /** encodeExi: the header carries the options, so that a decoder need
     *  not know them. */
    includeOptions?: boolean;
    /** encodeExi: the stream is Canonical EXI (W3C Recommendation 7 June
     *  2018). */
    canonical?: boolean;
    /** encodeExi: the header's options name the schemaId (EXI 1.0, 5.4). */
    includeSchemaId?: boolean;
    /** encodeExi, with canonical: the header leaves the options document
     *  out (Canonical EXI, omitOptionsDocument). */
    omitOptionsDocument?: boolean;
    /** encodeExi, with canonical: date-times are written in UTC (Canonical
     *  EXI, utcTime). */
    utcTime?: boolean;
    /** encodeExi, with selfContained: the elements written self-contained,
     *  so that each can be read on its own (EXI 1.0, 8.5.4.4.1), each an
     *  NCName in no namespace or Q{uri}local. */
    selfContainedElements?: string[];
    /** Schema-informed grammars from a compiled schema of this processor
     *  (Processor.compileSchema); without it the built-in grammars. */
    schema?: Schema;
}
/** Header metadata read from a precompiled `.sxmlc` container without loading it. */
export interface ProgramInfo {
    /** Source language of the compiled program (`xpath`, `xquery`, `xslt`, or `schematron`). */
    language: ProgramLanguage;
    /** Encoded bytecode format recorded in the container header. */
    codeFormat: ProgramCodeFormat;
    /** Container binary format version. */
    formatVersion: number;
    /** Bitmask of optional features required to load and execute this program. */
    requiredOptionalFeaturesMask: number;
    /** Byte length of the serialized bytecode payload following the header. */
    payloadByteCount: number;
    /** Fingerprint of the runtime native-function table used at compile time. */
    nativeTableFingerprint: bigint;
    /** Fingerprint of the enabled optional features at compile time. */
    featuresFingerprint: bigint;
}
/** Top-level metadata read from `fast.xml` inside a `.fast` bundle. */
export interface BundleInfo {
    /** Bundle name declared in `fast.xml`. */
    name: string;
    /** Base URI against which relative entry URIs were resolved. */
    baseUri: string;
    /** Default entry URI executed by `Processor.runBundle` and `sxml run`. */
    entrypointUri: string;
    /** Language of the default entrypoint (`xpath`, `xquery`, `xslt`, `schematron`, or `none`). */
    entrypointLanguage: ProgramLanguage;
    /** Bitmask of optional features required by entries in this bundle. */
    requiredOptionalFeaturesMask: number;
    /** Manifest schema version (`1`). */
    formatVersion: number;
    /** Number of entries declared in `fast.xml`. */
    entryCount: number;
    /** True when the `.fast` archive was compressed. */
    isCompressed: boolean;
}
/** Metadata for one entry inside an SXML application bundle. */
export interface BundleEntryInfo {
    /** Internal archive path for this entry. */
    path: string;
    /** Resolved logical URI used by `fn:doc`, `fn:transform`, and `Bundle.readEntry`. */
    uri: string;
    /** Optional media type recorded in `fast.xml`. */
    mediaType: string;
    /** Optional Schematron validation phase recorded in `fast.xml`. */
    phase: string;
    /** Logical role of this entry (`xquery`, `xslt`, `xpath`, `schematron`, `xml`, `json`, etc.). */
    kind: BundleEntryKind;
    /** Payload encoding (`raw`, `sxmlc`, or `exi`). */
    encoding: BundleEntryEncoding;
    /** Byte length of the entry payload. */
    byteCount: number;
    /** True when payload bytes were loaded into memory (false when opened via `inspectBundle`). */
    isLoaded: boolean;
}
/** Options for opening an SXML application bundle. */
export interface BundleOpenOptions {
    /** Maximum total uncompressed bytes accepted; 0 or omitted uses 256 MiB. */
    maximumUncompressedByteCount?: number;
}
/** One entry to package when writing an SXML application bundle. */
export interface BundleWriteEntry {
    /** Archive path recorded inside the bundle. */
    path: string;
    /** Logical URI resolved against `BundleWriteRequest.baseUri`. */
    uri: string;
    /** Logical role of the entry. */
    kind: BundleEntryKind;
    /** Payload encoding (`raw` by default, `sxmlc`, or `exi`). */
    encoding?: BundleEntryEncoding;
    /** Optional media type recorded in `fast.xml`. */
    mediaType?: string;
    /** Optional Schematron phase recorded in `fast.xml`. */
    phase?: string;
    /** Entry payload bytes or UTF-8 string. */
    content: Uint8Array | string;
}
/** Request to write a `.fast` SXML application bundle. */
export interface BundleWriteRequest {
    /** Compression mode (`gzip` by default, or `none` for uncompressed zero-copy bundles). */
    compression?: BundleCompression;
    /** Bundle name recorded in `fast.xml`. */
    name?: string;
    /** Base URI for relative entry URIs (conventionally `fast://<name>/`). */
    baseUri?: string;
    /** Default entrypoint URI executed by `Processor.runBundle` and `sxml run`. */
    entrypointUri?: string;
    /** Language of the default entrypoint. */
    entrypointLanguage?: ProgramLanguage;
    /** Entries to write after `fast.xml`. */
    entries: readonly BundleWriteEntry[];
}
/** Options for executing an entry from a `.fast` SXML application bundle. */
export interface BundleRunOptions {
    /** Logical entry URI to execute; defaults to `bundle.info.entrypointUri`. */
    entryUri?: string;
    /** Context item (for XPath/XQuery) or source document / initial match selection (for XSLT). */
    context?: Input;
    /** External variables (XPath/XQuery) or stylesheet parameters (XSLT). */
    variables?: Record<string, Input>;
}
/** Options for disassembling a compiled program's linear register bytecode. */
export interface DisassembleOptions {
    /** Output format: `'text'` (default), `'json'`, or `'xml'`. */
    format?: ProgramDisassemblyFormat;
    /** Omit source file, line, and column annotations. */
    omitSourceLocations?: boolean;
    /** Omit constant-pool previews and constant table entries. */
    omitConstants?: boolean;
    /** Optional 1-based function index; 0 or omitted disassembles every function. */
    functionIndex?: number;
}
/** Source location attached to a disassembled function or instruction. */
export interface ProgramDisassemblySource {
    /** Source file or URI name. */
    name: string;
    /** 1-based line number. */
    line: number;
    /** 1-based column number. */
    column: number;
}
/** One entry in a disassembled program's constant pool. */
export interface ProgramDisassemblyConstant {
    /** Zero-based constant pool index. */
    index: number;
    /** Human-readable preview of the constant value. */
    value: string;
}
/** One global variable or stylesheet parameter in a disassembled program. */
export interface ProgramDisassemblyGlobal {
    /** Zero-based global slot index. */
    index: number;
    /** Namespace URI of the variable name (empty for no namespace). */
    namespace_uri: string;
    /** Local name of the variable. */
    local_name: string;
    /** True when the variable is declared external. */
    external: boolean;
    /** True when the global is an XSLT stylesheet parameter. */
    stylesheet_parameter: boolean;
    /** Function index that initializes this global, or 0 if none. */
    initializer_function: number;
}
/** One source module recorded in a disassembled program. */
export interface ProgramDisassemblyModule {
    /** Zero-based module index. */
    index: number;
    /** Source name or URI of the module. */
    source_name: string;
    /** Static base URI of the module. */
    static_base_uri: string;
}
/** One linear register VM instruction in a disassembled function. */
export interface ProgramDisassemblyInstruction {
    /** Zero-based instruction program counter. */
    pc: number;
    /** Numeric opcode identifier. */
    opcode: number;
    /** Symbolic instruction mnemonic. */
    mnemonic: string;
    /** Instruction flag bits. */
    flags: number;
    /** Destination register slot index. */
    destination: number;
    /** Primary immediate or pool operand. */
    operand: number;
    /** Branch target program counter, when applicable. */
    branch_target_pc: number;
    /** Formatted operand list. */
    operands: string;
    /** Complete formatted disassembly line for this instruction. */
    text: string;
    /** Optional source location span for this instruction. */
    source?: ProgramDisassemblySource;
}
/** One compiled function in a disassembled program. */
export interface ProgramDisassemblyFunction {
    /** Zero-based function index. */
    index: number;
    /** True for the program's main entrypoint function. */
    is_main: boolean;
    /** Namespace URI of the function name (empty for anonymous/main). */
    namespace_uri: string;
    /** Local name of the function. */
    local_name: string;
    /** Number of parameters accepted by this function. */
    parameter_count: number;
    /** Number of register frame slots required by this function. */
    slot_count: number;
    /** Entry program counter. */
    entry_pc: number;
    /** First instruction program counter. */
    first_pc: number;
    /** Number of instructions in this function. */
    instruction_count: number;
    /** Optional source location for the function definition. */
    source?: ProgramDisassemblySource;
    /** Ordered register instructions belonging to this function. */
    instructions: ProgramDisassemblyInstruction[];
}
/** Structured bytecode disassembly returned by `inspectBytecode()`. */
export interface ProgramDisassembly {
    /** Source language of the disassembled program. */
    language: ProgramLanguage;
    /** True when linear register bytecode IR is present. */
    has_ir: boolean;
    /** Number of compiled functions. */
    function_count: number;
    /** Total instruction count across all functions. */
    instruction_count: number;
    /** Number of entries in the constant pool. */
    constant_count: number;
    /** Number of global variables and parameters. */
    global_count: number;
    /** Number of source modules. */
    module_count: number;
    /** Number of source location spans. */
    span_count: number;
    /** Constant pool table. */
    constants: ProgramDisassemblyConstant[];
    /** Global variable declarations. */
    globals: ProgramDisassemblyGlobal[];
    /** Source modules included in the program. */
    modules: ProgramDisassemblyModule[];
    /** Disassembled functions and their instructions. */
    functions: ProgramDisassemblyFunction[];
}
/** A failure in sxml: a static, dynamic or type error of the expression
 *  (with its error code), a document that is not well-formed, a limit, or
 *  out of memory. */
export declare class SxmlError extends Error {
    /** The status, such as 'DYNAMIC_ERROR' or 'MALFORMED_INPUT'. */
    readonly status: string;
    /** The error code as prefix:local, such as 'err:FOAR0001'; '' when the
     *  status has none. */
    readonly code: string;
    readonly codeNamespaceUri: string;
    readonly codeLocalName: string;
    readonly description: string;
    /** The module or document the location is in: 'expression', 'query',
     *  a module's URI; '' when unknown. */
    readonly sourceName: string;
    readonly lineNumber: number;
    readonly columnNumber: number;
    constructor(fields: {
        status: string;
        codeNamespaceUri: string;
        codeLocalName: string;
        codePrefix: string;
        description: string;
        sourceName?: string;
        lineNumber: number;
        columnNumber: number;
    });
}
/** A schema that does not compile: every error, with the first as the
 *  SxmlError's own code, description and location. */
export declare class SchemaError extends SxmlError {
    readonly reports: readonly SchemaReport[];
    constructor(error: SxmlError, reports: SchemaReport[]);
}
/** The loaded module: makes processors. One per page or process is enough;
 *  processors made from it are independent. */
export declare class Sxml {
    /** The library version, such as '0.2.0'. */
    readonly version: string;
    /** The optional features of the module: all of them (D272; 'test' adds
     *  nothing, it checks that the list reaches the processor). */
    readonly features: readonly string[];
    private readonly registry;
    private readonly bundleRegistry;
    /** Validates a `.sxmlc` container header and CRC-32 checksum and returns its metadata. */
    inspectProgram(image: Uint8Array): ProgramInfo;
    /** Reads only `fast.xml` from a `.fast` bundle without loading payloads. */
    inspectBundle(archive: Uint8Array): Bundle;
    /** Opens a `.fast` SXML application bundle. */
    openBundle(archive: Uint8Array, options?: BundleOpenOptions): Bundle;
    private openBundleWith;
    createProcessor(options?: ProcessorOptions): Processor;
    /**
     * Loads a tree-sitter language file (tree-sitter-NAME.wasm, as
     * `tree-sitter build --wasm` writes it) into this module for
     * tree-sitter:parse: links it into sxml.wasm (src/linker.ts) and checks
     * its ABI and queries. Give it to processors with createProcessor({
     * codeLanguages }). It stays loaded as long as this Sxml. Rejects with
     * an Error that says what is wrong with the file, the name or a query.
     */
    loadCodeLanguage(options: CodeLanguageOptions): Promise<CodeLanguage>;
}
/** A tree-sitter language loaded by Sxml.loadCodeLanguage, for
 *  createProcessor({ codeLanguages }). */
export declare class CodeLanguage {
    /** Its name in tree-sitter:parse. */
    readonly name: string;
    /** The grammar's tree-sitter language ABI, 13 to 15. */
    readonly abiVersion: number;
}
/** Loads and instantiates sxml.wasm. */
export declare function load(options?: LoadOptions): Promise<Sxml>;
/** A processor (include/sxml/processor.h): its name pool, types and items.
 *  Values and expressions belong to the processor that made them. */
export declare class Processor {
    private readonly state;
    /** Parses an XML document and returns its document node. */
    parse(xml: string | Uint8Array, options?: {
        uri?: string;
    }): Value;
    /** Compiles an XPath 4.0 expression, for evaluating it many times. */
    compile(expression: string, options?: CompileOptions): XPathExpression;
    /** Compiles and evaluates an expression once; the variables are those
     *  options.variables names. */
    evaluate(expression: string, options?: StaticOptions & EvaluateOptions): Value;
    /** Compiles an XQuery 4.0 main module, with the library modules it
     *  imports (the resolver is asked for them, kind 'xquery-module'), for
     *  evaluating it many times. */
    compileQuery(query: string, options?: QueryCompileOptions): XQuery;
    /** Compiles an XSLT 4.0 stylesheet, with the modules it includes and
     *  imports (kind 'xslt-module') and the packages it uses (kind
     *  'xslt-package'), for running it many times. A stylesheet with errors
     *  throws a SchemaError with every error as its reports (codes with
     *  their prefix, such as 'err:XPST0003'). */
    compileStylesheet(stylesheet: string | Uint8Array, options?: StylesheetCompileOptions): Stylesheet;
    /** Compiles an XSD 1.1 schema from one or more schema documents (a
     *  string is a document's text), with every document they include,
     *  import, redefine or override (the resolver is asked, kind
     *  'schema-document'). Throws a SchemaError with every report when the
     *  schema has errors. */
    compileSchema(documents: string | SchemaDocument | (string | SchemaDocument)[], options?: SchemaCompileOptions): Schema;
    /** Compiles a Schematron schema (ISO/IEC 19757-3:2025) from its text or
     *  its URI (the resolver is asked, kind 'xml-document', for it and for
     *  the documents its include and extends href name), for the phase
     *  options.phase names (an id, '#ALL', '#ANY', or '#DEFAULT', the
     *  default) with the schema parameters options.parameters gives. Throws a
     *  SchemaError with every error when it does not compile (codes such as
     *  'schematron:syntax', 'err:XPST0003'). */
    compileSchematron(schema: string | SchemaDocument, options?: SchematronCompileOptions): Schematron;
    /** Validates a `.sxmlc` container header and CRC-32 checksum and returns its metadata. */
    inspectProgram(image: Uint8Array): ProgramInfo;
    /** Reads only `fast.xml` from a `.fast` bundle without loading payloads. */
    inspectBundle(archive: Uint8Array): Bundle;
    /** Opens a `.fast` SXML application bundle. */
    openBundle(archive: Uint8Array, options?: BundleOpenOptions): Bundle;
    /** Mounts `bundle` as this processor's primary resource resolver, or
     *  unmounts with `null`: resources are asked of the bundle first, then
     *  of the processor's resolver. Keep the bundle open while it is
     *  mounted. */
    mountBundle(bundle: Bundle | null): void;
    /**
     * Temporarily mounts `bundle` (or opens raw `.fast` bytes), executes its
     * entrypoint (or `options.entryUri`), restores any previously mounted bundle,
     * and returns the resulting XDM `Value`. Supports XPath, XQuery, and XSLT
     * entrypoints; for Schematron validation, mount the bundle and call
     * `loadSchematron(bundle.readEntry(uri))`.
     */
    runBundle(bundle: Bundle | Uint8Array, options?: BundleRunOptions): Value;
    /** Packages entries into a `.fast` SXML application bundle. */
    writeBundle(request: BundleWriteRequest): Uint8Array;
    /** Loads a precompiled XPath 4.0 expression from a `.sxmlc` container image. */
    loadExpression(image: Uint8Array): XPathExpression;
    /** Loads a precompiled XQuery 4.0 main module from a `.sxmlc` container image. */
    loadQuery(image: Uint8Array): XQuery;
    /** Loads a precompiled XSLT 4.0 stylesheet from a `.sxmlc` container image. */
    loadStylesheet(image: Uint8Array): Stylesheet;
    /** Loads a precompiled ISO Schematron schema from a `.sxmlc` container image. */
    loadSchematron(image: Uint8Array): Schematron;
    /** Converts JSON-like data to a value (see JsonData). */
    value(data: Input): Value;
    /** Serializes a value: by the adaptive method without options, else as
     *  fn:serialize with them (method xml unless they name another). */
    serialize(value: Value, options?: SerializationOptions): string;
    /** Serializes a value as serialize() does, writing the output to sink a
     *  chunk at a time instead of returning it (D294). */
    serializeTo(value: Value, sink: OutputSink, options?: SerializationOptions): void;
    /** Encodes a document or element node as an EXI stream (Efficient XML
     *  Interchange 1.0) with options: by default bit-packed, with the
     *  built-in grammars, keeping elements, attributes and text only. Throws
     *  a TypeError or RangeError for options it does not take, and an
     *  SxmlError for a value that is not one document or element node or
     *  content the options cannot represent. */
    encodeExi(node: Value, options?: ExiOptions): Uint8Array;
    /** Decodes an EXI stream into a new document and returns its document
     *  node, as parse() does for XML text. options are those the stream was
     *  encoded with, needed when its header does not carry them;
     *  options.uri is the document URI. A stream that is not EXI throws an
     *  SxmlError with status 'MALFORMED_INPUT'. */
    parseExi(stream: Uint8Array, options?: ExiOptions & {
        uri?: string;
    }): Value;
    /** Releases the processor and every value and expression made with it. */
    dispose(): void;
    /** The allocations the processor holds, for leak checks in tests; after
     *  dispose(), those that were left when it was destroyed (0 unless the
     *  package or sxml leaked). */
    liveAllocationCount(): number;
}
/** A compiled XPath 4.0 expression (include/sxml/xpath.h). */
export declare class XPathExpression {
    readonly processor: Processor;
    /** The external variables, in the order compile() was given them. */
    readonly variables: readonly string[];
    private readonly handle;
    /** Evaluates the expression; the result is a new value. */
    evaluate(options?: EvaluateOptions): Value;
    /** Serializes this compiled XPath expression into a portable `.sxmlc` image. */
    save(): Uint8Array;
    /** Streams this compiled XPath expression's `.sxmlc` container to `sink`. */
    saveTo(sink: OutputSink): void;
    /** Disassembles this expression's linear register bytecode in text, JSON, or XML format. */
    disassemble(options?: DisassembleOptions): string;
    /** Streams this expression's bytecode disassembly to `sink`. */
    disassembleTo(sink: OutputSink, options?: DisassembleOptions): void;
    /** Returns the structured bytecode disassembly (functions, instructions, constants, globals). */
    inspectBytecode(options?: Omit<DisassembleOptions, 'format'>): ProgramDisassembly;
    dispose(): void;
}
/** A compiled XQuery 4.0 main module (include/sxml/xquery.h).
 *  Processor.compileQuery makes it. */
export declare class XQuery {
    readonly processor: Processor;
    /** Whether its body is an updating expression (XQUF 3.0, 2.2): its
     *  result is then empty and its changes go to options.updates. */
    readonly isUpdating: boolean;
    private readonly handle;
    /** Evaluates the query; the result is a new value. */
    evaluate(options?: QueryEvaluateOptions): Value;
    /** Serializes a value with the serialization parameters the query's
     *  output declarations give (XQuery 4.0, 5.22: method xml unless they
     *  name another). Value.serialize(options) uses options instead. */
    serialize(value: Value): string;
    /** Serializes a value as serialize() does, writing the output to sink a
     *  chunk at a time instead of returning it (D294). */
    serializeTo(value: Value, sink: OutputSink): void;
    /** Evaluates the query and serializes its result as serialize() does. */
    run(options?: QueryEvaluateOptions): string;
    /** Evaluates the query and writes its serialized result to sink a chunk
     *  at a time, as serializeTo() does (D294). */
    runTo(sink: OutputSink, options?: QueryEvaluateOptions): void;
    private serializeOutput;
    /** Serializes this compiled XQuery module into a portable `.sxmlc` image. */
    save(): Uint8Array;
    /** Streams this compiled XQuery module's `.sxmlc` container to `sink`. */
    saveTo(sink: OutputSink): void;
    /** Disassembles this query's linear register bytecode in text, JSON, or XML format. */
    disassemble(options?: DisassembleOptions): string;
    /** Streams this query's bytecode disassembly to `sink`. */
    disassembleTo(sink: OutputSink, options?: DisassembleOptions): void;
    /** Returns the structured bytecode disassembly (functions, instructions, constants, globals). */
    inspectBytecode(options?: Omit<DisassembleOptions, 'format'>): ProgramDisassembly;
    dispose(): void;
}
/** A compiled XSLT 4.0 stylesheet (include/sxml/xslt.h).
 *  Processor.compileStylesheet makes it. */
export declare class Stylesheet {
    readonly processor: Processor;
    private readonly handle;
    /** Runs one transformation (XSLT 4.0, 2.3): applies templates to the
     *  source, or calls options.initialTemplate or options.initialFunction. */
    transform(options?: TransformOptions): TransformResult;
    /** Serializes this compiled XSLT stylesheet into a portable `.sxmlc` image. */
    save(): Uint8Array;
    /** Streams this compiled XSLT stylesheet's `.sxmlc` container to `sink`. */
    saveTo(sink: OutputSink): void;
    /** Disassembles this stylesheet's linear register bytecode in text, JSON, or XML format. */
    disassemble(options?: DisassembleOptions): string;
    /** Streams this stylesheet's bytecode disassembly to `sink`. */
    disassembleTo(sink: OutputSink, options?: DisassembleOptions): void;
    /** Returns the structured bytecode disassembly (functions, instructions, constants, globals). */
    inspectBytecode(options?: Omit<DisassembleOptions, 'format'>): ProgramDisassembly;
    dispose(): void;
}
/** A compiled XSD 1.1 schema (include/sxml/schema.h).
 *  Processor.compileSchema makes it. */
export declare class Schema {
    readonly processor: Processor;
    private readonly handle;
    /** Validates a document (XSD 1.1 Part 1, 5.2): XML text, parsed and
     *  validated in one pass so that reports have its lines and columns, or
     *  a document or element node of this processor. An invalid document is
     *  not an exception: see the result's validity and reports. Text that
     *  is not well-formed throws, as Processor.parse does. */
    validate(input: Value | string | Uint8Array, options?: ValidateOptions): ValidationResult;
    dispose(): void;
}
/** A compiled Schematron schema (include/sxml/schematron.h).
 *  Processor.compileSchematron makes it. */
export declare class Schematron {
    readonly processor: Processor;
    /** The schema's title, schemaVersion, schematronEdition (any value, as
     *  written) and queryBinding; empty when absent. */
    readonly title: string;
    readonly schemaVersion: string;
    readonly schematronEdition: string;
    readonly queryBinding: string;
    /** The phase compiled ('#DEFAULT' resolved). */
    readonly phase: string;
    /** The schema's warnings (code 'schematron:compatibility'): a parameter
     *  named twice in one pattern instance, a pattern's let read by another
     *  pattern, a rule's let after its assertions. Read as their authors
     *  mean them; each names the clause it deviates from. */
    readonly warnings: readonly SchemaReport[];
    private readonly handle;
    /** Validates a document: XML text, parsed with its locations, or a node
     *  of this processor. Findings are not exceptions: see the result. A
     *  dynamic error in the rules, or text that is not well-formed, throws. */
    validate(input: Value | string | Uint8Array, options?: SchematronValidateOptions): SchematronResult;
    /** Serializes this compiled ISO Schematron schema into a portable `.sxmlc` image. */
    save(): Uint8Array;
    /** Streams this compiled ISO Schematron schema's `.sxmlc` container to `sink`. */
    saveTo(sink: OutputSink): void;
    /** Disassembles this schema's linear register bytecode in text, JSON, or XML format. */
    disassemble(options?: DisassembleOptions): string;
    /** Streams this schema's bytecode disassembly to `sink`. */
    disassembleTo(sink: OutputSink, options?: DisassembleOptions): void;
    /** Returns the structured bytecode disassembly (functions, instructions, constants, globals). */
    inspectBytecode(options?: Omit<DisassembleOptions, 'format'>): ProgramDisassembly;
    dispose(): void;
}
/** An XDM value: a sequence of items in its processor (a parsed document,
 *  an evaluation's result). */
export declare class Value {
    readonly processor: Processor;
    private readonly handle;
    /** Serializes the value (Processor.serialize). */
    serialize(options?: SerializationOptions): string;
    /** Serializes the value to sink a chunk at a time
     *  (Processor.serializeTo). */
    serializeTo(sink: OutputSink, options?: SerializationOptions): void;
    /** The value by the adaptive method: items one per line, strings
     *  quoted, nodes as XML. */
    toString(): string;
    dispose(): void;
}
/** An immutable multi-language SXML application bundle opened from `.fast`. */
export declare class Bundle {
    /** Top-level metadata read from `fast.xml`. */
    readonly info: BundleInfo;
    /** Ordered entry metadata declared in `fast.xml`. */
    readonly entries: readonly BundleEntryInfo[];
    private readonly module;
    private opened;
    /** Looks up a logical URI and returns its zero-based entry index, or `null` when absent. */
    findUri(uri: string): number | null;
    /** Returns a copy of the loaded payload bytes for an entry index or logical URI. */
    readEntry(indexOrUri: number | string): Uint8Array;
    /** Releases the bundle and all loaded entry buffers. */
    dispose(): void;
}
