// sxml for JavaScript: XML parsing, XPath 4.0, XQuery 4.0, XSLT 4.0, XSD 1.1
// validation and serialization in Node.js and browsers, over sxml.wasm
// (docs/DECISIONS.md, D10, D138, D272).
//
//     import { load } from '@tinyactors/sxml';
//     const sxml = await load();
//     const processor = sxml.createProcessor();
//     const book = processor.parse('<book><title>XPath</title></book>');
//     processor.evaluate('//title/string()', { context: book }).toString();
//     // '"XPath"' (the adaptive method of Serialization 4.0)
//
// The one module has every language and every optional feature (D272):
// XQuery 4.0 (Processor.compileQuery), XSLT 4.0 (Processor.compileStylesheet)
// and XSD 1.1 validation (Processor.compileSchema) besides XPath, and EXI
// (Processor.encodeExi and Processor.parseExi, D333).
//
// Every object that owns memory in the module (Processor, XPathExpression,
// XQuery, Stylesheet, Schema, Value) has dispose(); one that is never disposed is released when it is
// garbage collected (FinalizationRegistry). Every call goes into core
// through sxml_call (D342), over the structs of core-types.ts.

import {
  BUNDLE_COMPRESSIONS,
  BUNDLE_ENTRY_ENCODINGS,
  BUNDLE_ENTRY_KINDS,
  type BundleCompression,
  type BundleEntryEncoding,
  type BundleEntryKind,
  EXI_ALIGNMENTS,
  type ExiAlignment,
  PROGRAM_CODE_FORMATS,
  PROGRAM_DISASSEMBLY_FORMATS,
  PROGRAM_LANGUAGES,
  type ProgramCodeFormat,
  type ProgramDisassemblyFormat,
  type ProgramLanguage,
  RESOURCE_KINDS,
  RESULT_DELIVERIES,
  type ResourceKind,
  type ResultDelivery,
  SOURCE_LOCATION_POLICIES,
  type SourceLocationPolicy,
  VALIDITIES,
  type ValidationMode,
  type Validity,
} from './generated.ts';
import { Core, type CoreExports } from './core-call.ts';
import * as C from './core-types.ts';
import { CORE_ENUM } from './core-types.ts';
import {
  ChunkedOutput,
  CoreExpression,
  type CoreMessage,
  type CoreOwned,
  CoreProcessor,
  type CoreValue,
  statusName,
} from './core-processor.ts';
import {
  compileQuery,
  compileSchema,
  compileSchematron,
  compileStylesheet,
  type CoreExiEncoding,
  type CoreExiOptions,
  CoreQuery,
  type CoreResultDocument,
  type CoreSchema,
  type CoreSchematron,
  type CoreStylesheet,
  type CoreTransformInputs,
  type CoreUpdate,
  encodeExi,
  evaluateQuery,
  parseExi,
  serializeQueryOutput,
  transform,
  validate,
  validateSchematron,
} from './core-languages.ts';
import {
  bundleProgram,
  type CoreBundle,
  type CoreProgram,
  disassembleProgram,
  inspectProgram,
  loadExpression,
  loadQuery,
  loadSchematron,
  loadStylesheet,
  openBundle,
  saveProgram,
  writeBundle,
} from './core-programs.ts';
import { linkLanguageModule } from './linker.ts';
import { type ChunkSource, type GatheredDocument, type OutputSink, OutputRouter } from './stream.ts';
import { wasiImports } from './wasi.ts';

export type {
  BundleCompression,
  BundleEntryEncoding,
  BundleEntryKind,
  ExiAlignment,
  ProgramCodeFormat,
  ProgramDisassemblyFormat,
  ProgramLanguage,
  ResourceKind,
  ResultDelivery,
  SourceLocationPolicy,
  ValidationMode,
  Validity,
} from './generated.ts';

export {
  type ChunkSource,
  type NodeWritable,
  nodeStreamSink,
  type OutputSink,
  type OutputSinkObject,
  outputReadableStream,
  textSink,
  writableStreamSink,
} from './stream.ts';

// ------------------------------------------------------------------ Types

/** Where load() finds sxml.wasm: a URL or path, the bytes, a compiled
 *  module, or a fetch Response. */
export type WasmSource =
  | string
  | URL
  | BufferSource
  | WebAssembly.Module
  | Response
  | PromiseLike<Response>;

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
export type JsonData = string | number | boolean | null | JsonData[] | { [key: string]: JsonData };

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

// ----------------------------------------------------------------- XQuery

export interface QueryCompileOptions extends StaticOptions {}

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

// ------------------------------------------------------------------- XSLT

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

// -------------------------------------------------------------------- XSD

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

// -------------------------------------------------------------------- EXI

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

/** The alignments of ExiOptions, in sxml_exi_alignment's order. */
const exi_alignments: readonly string[] = EXI_ALIGNMENTS;
/** The items of ExiOptions.preserve. */
const exi_preserved_items: readonly string[] = ['comments', 'pis', 'dtd', 'prefixes', 'lexical-values'];

/** An optional count of ExiOptions; a RangeError for a number that is not
 *  an integer from 0 to 2^32 - 1. */
function exiCount(name: string, count: number | undefined): number | undefined {
  if (count === undefined) {
    return undefined;
  }
  if (typeof count !== 'number') {
    throw new TypeError(`sxml: the EXI option ${name} is not a number`);
  }
  if (!Number.isInteger(count) || count < 0 || count > 0xffffffff) {
    throw new RangeError(`sxml: the EXI option ${name} is not an integer from 0 to 4294967295`);
  }
  return count;
}

/** Whether an optional flag of ExiOptions is set; a TypeError for a value
 *  that is not a boolean. */
function exiFlag(name: string, flag: boolean | undefined): boolean {
  if (flag !== undefined && typeof flag !== 'boolean') {
    throw new TypeError(`sxml: the EXI option ${name} is not a boolean`);
  }
  return flag === true;
}

/** options as core takes them, checked: a TypeError for an unknown
 *  alignment or preserve item, a RangeError for a count out of range.
 *  schema is the compiled schema's, 0 for none. */
function exiOptions(options: ExiOptions, schema: number): CoreExiOptions {
  const alignment = exi_alignments.indexOf(options.alignment ?? 'bit-packed');
  if (alignment < 0) {
    throw new TypeError(`sxml: unknown EXI alignment ${String(options.alignment)}`);
  }
  const preserve: unknown = options.preserve ?? [];
  if (!Array.isArray(preserve)) {
    throw new TypeError('sxml: the EXI option preserve is not an array');
  }
  for (const item of preserve as unknown[]) {
    if (typeof item !== 'string' || !exi_preserved_items.includes(item)) {
      throw new TypeError(`sxml: unknown EXI preserve item ${String(item)}`);
    }
  }
  const preserves = (item: string): boolean => (preserve as unknown[]).includes(item);
  return {
    alignment,
    preservesComments: preserves('comments'),
    preservesProcessingInstructions: preserves('pis'),
    preservesDtd: preserves('dtd'),
    preservesPrefixes: preserves('prefixes'),
    preservesLexicalValues: preserves('lexical-values'),
    isFragment: exiFlag('fragment', options.fragment),
    isStrict: exiFlag('strict', options.strict),
    allowsSelfContained: exiFlag('selfContained', options.selfContained),
    blockSize: exiCount('blockSize', options.blockSize),
    valueMaxLength: exiCount('valueMaxLength', options.valueMaxLength),
    valuePartitionCapacity: exiCount('valuePartitionCapacity', options.valuePartitionCapacity),
    schema,
  };
}

// ----------------------------------------------------------------- Errors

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
export class SxmlError extends Error {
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
  }) {
    const code =
      fields.codeLocalName === ''
        ? ''
        : fields.codePrefix !== ''
          ? `${fields.codePrefix}:${fields.codeLocalName}`
          : fields.codeNamespaceUri !== ''
            ? `Q{${fields.codeNamespaceUri}}${fields.codeLocalName}`
            : fields.codeLocalName;
    const where = fields.lineNumber > 0 ? `${fields.lineNumber}:${fields.columnNumber}: ` : '';
    const what = fields.description !== '' ? fields.description : fields.status;
    super(`${where}${code !== '' ? `${code}: ` : ''}${what}`);
    this.name = 'SxmlError';
    this.status = fields.status;
    this.code = code;
    this.codeNamespaceUri = fields.codeNamespaceUri;
    this.codeLocalName = fields.codeLocalName;
    this.description = fields.description;
    this.sourceName = fields.sourceName ?? '';
    this.lineNumber = fields.lineNumber;
    this.columnNumber = fields.columnNumber;
  }
}

/** A schema that does not compile: every error, with the first as the
 *  SxmlError's own code, description and location. */
export class SchemaError extends SxmlError {
  readonly reports: readonly SchemaReport[];

  constructor(error: SxmlError, reports: SchemaReport[]) {
    const prefix = /^([^:{}]+):/.exec(error.code)?.[1] ?? '';
    super({ ...error, codePrefix: prefix });
    this.name = 'SchemaError';
    this.reports = Object.freeze(reports);
  }
}

// -------------------------------------------------------------- The module

interface Exports extends CoreExports {
  _initialize(): void;
  // For language modules (src/linker.ts, D293): the function table, the
  // stack pointer and the C library functions of external scanners.
  __indirect_function_table: WebAssembly.Table;
  __stack_pointer: WebAssembly.Global;
}

const encoder = new TextEncoder();
const decoder = new TextDecoder();

/** What a finalizer needs: kept apart from the JavaScript object, which is
 *  gone by then. Without owned, the processor itself. */
interface Held {
  state: ProcessorState;
  owned: CoreOwned | undefined;
}

/** A processor over core and what was made with it, so that destroying it
 *  releases them first (they could not outlive it in C). */
class ProcessorState {
  readonly module: Sxml;
  /** The processor over core; undefined once destroyed. */
  core: CoreProcessor | undefined;
  /** What was made and not yet released. */
  readonly live = new Set<CoreOwned>();
  /** ProcessorOptions.outputChunkByteCount. */
  readonly outputChunkByteCount: number;
  /** parse-json($json), compiled when first needed. */
  jsonExpression: CoreExpression | undefined = undefined;
  /** The bundle mounted now, kept reachable while it is. */
  mountedBundle: Bundle | undefined = undefined;
  /** What destroy found still allocated. */
  leakedAllocationCount = 0;
  /** The processor's sxml_source_code_language_view and its array, made
   *  with malloc, which must outlive it; 0 for none. */
  readonly codeLanguageView: number;

  constructor(module: Sxml, core: CoreProcessor, outputChunkByteCount: number, codeLanguageView: number) {
    this.module = module;
    this.core = core;
    this.outputChunkByteCount = outputChunkByteCount;
    this.codeLanguageView = codeLanguageView;
  }

  /** Releases what was made unless the processor released it already. */
  release(owned: CoreOwned): void {
    if (this.core === undefined || !this.live.delete(owned)) {
      return;
    }
    owned.release();
  }

  /** Releases everything made, then the processor. */
  destroy(): void {
    const core = this.core;
    if (core === undefined) {
      return;
    }
    for (const owned of this.live) {
      owned.release();
    }
    this.live.clear();
    this.jsonExpression?.release();
    this.jsonExpression = undefined;
    this.mountedBundle = undefined;
    this.leakedAllocationCount = core.destroy();
    this.core = undefined;
    if (this.codeLanguageView !== 0) {
      this.module.core.free(this.codeLanguageView);
    }
  }
}

/**
 * What a processor made, held by the object the caller has (a value, an
 * expression, a query, a stylesheet, a schema or a Schematron schema). It
 * is released once: by dispose(), by disposing its processor, or by the
 * finalizer after the owner is unreachable.
 */
class Handle<T extends CoreOwned> {
  private owned: T | undefined;
  private readonly processor: Processor;
  private readonly what: string;

  constructor(owner: object, processor: Processor, owned: T, what: string) {
    this.processor = processor;
    this.owned = owned;
    this.what = what;
    processor.track(owner, owned);
  }

  /** What was made, checked usable. */
  get(): T {
    if (this.owned === undefined || !this.processor.isOpen) {
      throw disposed(this.what);
    }
    return this.owned;
  }

  dispose(owner: object): void {
    const owned = this.owned;
    if (owned !== undefined) {
      this.owned = undefined;
      this.processor.release(owner, owned);
    }
  }
}

function disposed(what: string): Error {
  return new Error(`sxml: this ${what} has been disposed`);
}

function outOfMemory(): SxmlError {
  return new SxmlError({
    status: 'OUT_OF_MEMORY',
    codeNamespaceUri: '',
    codeLocalName: '',
    codePrefix: '',
    description: 'Out of memory',
    lineNumber: 0,
    columnNumber: 0,
  });
}

/** A failure without an error record: a status and a description. */
function plainError(status: number, description: string): SxmlError {
  return new SxmlError({
    status: statusName(status),
    codeNamespaceUri: '',
    codeLocalName: '',
    codePrefix: '',
    description,
    lineNumber: 0,
    columnNumber: 0,
  });
}

/** Runs call, which serializes into router's sinks, and ends them as it
 *  ends: aborted with its failure, which is rethrown (what an abort throws
 *  is dropped), or closed, when what a close throws is thrown. */
function finishing<R>(router: OutputRouter | undefined, call: () => R): R {
  if (router === undefined) {
    return call();
  }
  let result: R;
  try {
    result = call();
  } catch (failure) {
    try {
      router.finish(true, failure);
    } catch {
      // The call's failure is the one to throw.
    }
    throw failure;
  }
  router.finish(false);
  return result;
}

/** The loaded module: makes processors. One per page or process is enough;
 *  processors made from it are independent. */
export class Sxml {
  /** @internal */
  readonly exports: Exports;
  /** Calls into core through sxml_call (D342). @internal */
  readonly core: Core;
  /** The library version, such as '0.2.0'. */
  readonly version: string;
  /** The optional features of the module: all of them (D272; 'test' adds
   *  nothing, it checks that the list reaches the processor). */
  readonly features: readonly string[];
  /** The DUCET served for 'collation-data' (LoadOptions.collationData).
   *  @internal */
  collationData: Uint8Array | undefined;
  private readonly registry: FinalizationRegistry<Held>;
  private readonly bundleRegistry: FinalizationRegistry<CoreBundle>;

  /** @internal Use load(). */
  constructor(exports: Exports) {
    this.exports = exports;
    const core = new Core(exports);
    this.core = core;
    this.registry = new FinalizationRegistry((held: Held) => {
      if (held.owned === undefined) {
        held.state.destroy();
      } else {
        held.state.release(held.owned);
      }
    });
    this.bundleRegistry = new FinalizationRegistry((bundle: CoreBundle) => bundle.release());
    const [version, features] = core.scoped((arena): [string, string[]] => {
      // sxml_version_text: a NUL-terminated string of static storage.
      const text = arena.call(C.VersionTextFrame).returned;
      const bytes = core.bytes();
      const end = bytes.indexOf(0, text);
      const all = arena.call(C.AllOptionalFeaturesFrame).returned;
      const names: string[] = [];
      for (let index = 0; index < all.optionalFeatureCount; index += 1) {
        const feature = core.at(C.OptionalFeature, all.optionalFeatures, index);
        names.push(core.text(arena.call(C.OptionalFeatureGetNameFrame, (frame) => frame.feature.copyFrom(feature)).returned));
      }
      return [decoder.decode(bytes.subarray(text, end)), names];
    });
    this.version = version;
    this.features = Object.freeze(features);
  }

  /** @internal */
  track(owner: object, held: Held): void {
    this.registry.register(owner, held, owner);
  }

  /** @internal */
  untrack(owner: object): void {
    this.registry.unregister(owner);
  }

  /** Validates a `.sxmlc` container header and CRC-32 checksum and returns its metadata. */
  inspectProgram(image: Uint8Array): ProgramInfo {
    if (!(image instanceof Uint8Array)) {
      throw new TypeError('sxml: image must be a Uint8Array');
    }
    const header = inspectProgram(this.core, image);
    if (typeof header === 'number') {
      throw plainError(header, 'invalid or unsupported .sxmlc program container');
    }
    return {
      language: PROGRAM_LANGUAGES[header.language] ?? 'none',
      codeFormat: PROGRAM_CODE_FORMATS[header.codeFormat] ?? 'none',
      formatVersion: header.formatVersion,
      requiredOptionalFeaturesMask: header.requiredOptionalFeaturesMask,
      payloadByteCount: header.payloadByteCount,
      nativeTableFingerprint: header.nativeTableFingerprint,
      featuresFingerprint: header.featuresFingerprint,
    };
  }

  /** Reads only `fast.xml` from a `.fast` bundle without loading payloads. */
  inspectBundle(archive: Uint8Array): Bundle {
    return this.openBundleWith(archive, true, undefined);
  }

  /** Opens a `.fast` SXML application bundle. */
  openBundle(archive: Uint8Array, options?: BundleOpenOptions): Bundle {
    return this.openBundleWith(archive, false, options);
  }

  private openBundleWith(archive: Uint8Array, inspectOnly: boolean, options: BundleOpenOptions | undefined): Bundle {
    if (!(archive instanceof Uint8Array)) {
      throw new TypeError('sxml: archive must be a Uint8Array');
    }
    const opened = openBundle(this.core, archive, inspectOnly, options?.maximumUncompressedByteCount ?? 0);
    if (typeof opened === 'number') {
      throw plainError(opened, 'invalid or unsupported sxml bundle archive');
    }
    try {
      const text = (view: C.ByteView): string => this.core.text(view);
      const info = opened.info((read): BundleInfo => ({
        name: text(read.name),
        baseUri: text(read.baseUri),
        entrypointUri: text(read.entrypointUri),
        entrypointLanguage: PROGRAM_LANGUAGES[read.entrypointLanguage] ?? 'none',
        requiredOptionalFeaturesMask: read.requiredOptionalFeaturesMask,
        formatVersion: read.formatVersion,
        entryCount: read.entryCount,
        isCompressed: read.isCompressed !== 0,
      }));
      const entries: BundleEntryInfo[] = [];
      for (let index = 0; index < info.entryCount; index += 1) {
        entries.push(
          opened.entry(index, (entry) => ({
            path: text(entry.path),
            uri: text(entry.uri),
            mediaType: text(entry.mediaType),
            phase: text(entry.phase),
            kind: BUNDLE_ENTRY_KINDS[entry.kind] ?? 'none',
            encoding: BUNDLE_ENTRY_ENCODINGS[entry.encoding] ?? 'raw',
            byteCount: entry.byteCount,
            isLoaded: entry.isLoaded !== 0,
          })),
        );
      }
      const bundle = new Bundle(this, opened, info, entries);
      this.bundleRegistry.register(bundle, opened, bundle);
      return bundle;
    } catch (failure) {
      opened.release();
      throw failure;
    }
  }

  /** @internal Releases a bundle disposed of explicitly. */
  releaseBundle(bundle: Bundle, opened: CoreBundle): void {
    this.bundleRegistry.unregister(bundle);
    opened.release();
  }

  createProcessor(options: ProcessorOptions = {}): Processor {
    const features = options.features ?? this.features;
    for (const name of features) {
      if (!this.features.includes(name)) {
        throw new Error(`sxml: this module has no optional feature '${name}'`);
      }
    }
    const stepCount = options.maximumEvaluationStepCount ?? 0;
    if (!Number.isSafeInteger(stepCount) || stepCount < 0) {
      throw new RangeError('sxml: maximumEvaluationStepCount must be a whole number from 0 to 2^53 - 1');
    }
    const locationPolicy = locationPolicies.indexOf(options.locations ?? 'automatic');
    if (locationPolicy < 0) {
      throw new RangeError("sxml: locations must be 'automatic', 'always' or 'never'");
    }
    const outputChunkByteCount = options.outputChunkByteCount ?? default_output_chunk_byte_count;
    if (!Number.isInteger(outputChunkByteCount) || outputChunkByteCount < 1) {
      throw new RangeError('sxml: outputChunkByteCount must be a positive integer');
    }
    const codeLanguageView = this.codeLanguageView(options.codeLanguages ?? []);
    const resolver = options.resolver;
    let core: CoreProcessor;
    try {
      core = new CoreProcessor(this.core, {
        resolver:
          resolver === undefined
            ? undefined
            : (request) =>
                resolver({
                  kind: RESOURCE_KINDS[request.kind] ?? 'xml-document',
                  uriReference: request.uriReference,
                  absoluteUri: request.absoluteUri,
                }),
        features,
        collationData: () => this.collationData,
        failingAllocationNumber: options.failingAllocationNumber ?? 0,
        locations: locationPolicy,
        stepLimit: stepCount,
        codeLanguages: codeLanguageView,
        error: (failure) => new SxmlError(failure),
      });
    } catch (failure) {
      if (codeLanguageView !== 0) {
        this.core.free(codeLanguageView);
      }
      throw failure;
    }
    const state = new ProcessorState(this, core, outputChunkByteCount, codeLanguageView);
    const processor = new Processor(state);
    this.track(processor, { state, owned: undefined });
    return processor;
  }

  /**
   * Loads a tree-sitter language file (tree-sitter-NAME.wasm, as
   * `tree-sitter build --wasm` writes it) into this module for
   * tree-sitter:parse: links it into sxml.wasm (src/linker.ts) and checks
   * its ABI and queries. Give it to processors with createProcessor({
   * codeLanguages }). It stays loaded as long as this Sxml. Rejects with
   * an Error that says what is wrong with the file, the name or a query.
   */
  async loadCodeLanguage(options: CodeLanguageOptions): Promise<CodeLanguage> {
    const exports = this.exports;
    const module = await compileModule(options.wasm);
    const functions = new Map<string, Function>();
    for (const [name, value] of Object.entries(exports)) {
      // The C library functions the build exports for external scanners
      // (bindings/javascript/CMakeLists.txt); sxml's own are sxml_.
      if (typeof value === 'function' && !name.startsWith('sxml_') && !name.startsWith('_')) {
        functions.set(name, value);
      }
    }
    const linked = await linkLanguageModule(
      module,
      {
        memory: exports.memory,
        table: exports.__indirect_function_table,
        stackPointer: exports.__stack_pointer,
        functions,
        reserve: (byteCount, alignment) => {
          const address = this.reserve(byteCount + alignment - 1);
          const aligned = Math.ceil(address / alignment) * alignment;
          this.core.bytes().fill(0, aligned, aligned + byteCount);
          return aligned;
        },
      },
      options.name,
    );
    const name = options.name ?? linked.functionName;
    // sxml_source_code_language (processor.h); the texts stay with the
    // language, as long as this Sxml.
    const language = this.core.at(C.SourceCodeLanguage, this.reserve(C.SourceCodeLanguage.sizeOf));
    const view = (field: C.ByteView, text: string | undefined): void => {
      const bytes = encoder.encode(text ?? '');
      field.bytes = this.reserve(bytes.byteLength);
      field.byteCount = bytes.byteLength;
      this.core.bytes().set(bytes, field.bytes);
    };
    view(language.languageName, name);
    language.grammar = linked.languageAddress;
    view(language.highlightsQuery, options.highlights);
    view(language.localsQuery, options.locals);
    view(language.injectionsQuery, options.injections);
    view(language.injectionRegex, options.injectionRegex);
    const [status, problem, abiVersion, byteOffset] = this.core.scoped((arena) => {
      const report = arena.struct(C.SourceCodeLanguageReport);
      const checked = arena.call(C.SourceCodeCheckLanguageFrame, (frame) => {
        frame.language = language.coreAddress;
        frame.report = report.coreAddress;
      }).returned;
      return [checked, report.problem, report.abiVersion, report.byteOffset];
    });
    if (status === CORE_ENUM.Status.OUT_OF_MEMORY) {
      throw outOfMemory();
    }
    if (status !== CORE_ENUM.Status.OK) {
      throw new Error(codeLanguageProblem(problem, { name, abiVersion, byteOffset }));
    }
    return new CodeLanguage(this, language, name, abiVersion);
  }

  /** malloc of sxml.wasm, for memory that outlives processors.
   *  @internal */
  reserve(byteCount: number): number {
    const address = this.exports.malloc(Math.max(byteCount, 1));
    if (address === 0) {
      throw outOfMemory();
    }
    return address;
  }

  /** A processor's sxml_source_code_language_view: the view, then a copy
   *  of each language; 0 for none. @internal */
  codeLanguageView(languages: readonly CodeLanguage[]): number {
    if (languages.length === 0) {
      return 0;
    }
    const names = new Set<string>();
    for (const language of languages) {
      if (language.module !== this) {
        throw new Error('sxml: this code language was loaded by another sxml module');
      }
      if (names.has(language.name)) {
        throw new Error(`sxml: two code languages are named '${language.name}'`);
      }
      names.add(language.name);
    }
    const address = this.reserve(C.SourceCodeLanguageView.sizeOf + languages.length * C.SourceCodeLanguage.sizeOf);
    const view = this.core.at(C.SourceCodeLanguageView, address);
    view.languages = address + C.SourceCodeLanguageView.sizeOf;
    view.languageCount = languages.length;
    languages.forEach((language, index) => {
      this.core.at(C.SourceCodeLanguage, view.languages, index).copyFrom(language.language);
    });
    return address;
  }
}

/** ProcessorOptions.outputChunkByteCount's default. */
const default_output_chunk_byte_count = 65536;

/** The values of ProcessorOptions.locations, in the order of the C
 *  enumeration sxml_source_location_policy. */
const locationPolicies: readonly string[] = SOURCE_LOCATION_POLICIES;

/** sxml_source_code_language_problem, as the sxml command words it
 *  (apps/sxml/code_languages.c). */
function codeLanguageProblem(
  problem: number,
  { name, abiVersion, byteOffset }: { name: string; abiVersion: number; byteOffset: number },
): string {
  const queries = ['highlights', 'locals', 'injections'];
  if (problem === CORE_ENUM.SourceCodeLanguageProblem.NAME) {
    return `sxml: '${name}' is no language name (ASCII letters, digits, '_', '-', '+' and '.')`;
  }
  if (problem === CORE_ENUM.SourceCodeLanguageProblem.ABI) {
    return `sxml: the grammar's ABI is ${abiVersion}; sxml reads 13 to 15`;
  }
  return `sxml: the ${queries[problem - 3] ?? 'highlights'} query does not fit the grammar at byte ${byteOffset}`;
}

/** A tree-sitter language loaded by Sxml.loadCodeLanguage, for
 *  createProcessor({ codeLanguages }). */
export class CodeLanguage {
  /** @internal */
  readonly module: Sxml;
  /** @internal Its sxml_source_code_language in the module's memory. */
  readonly language: C.SourceCodeLanguage;
  /** Its name in tree-sitter:parse. */
  readonly name: string;
  /** The grammar's tree-sitter language ABI, 13 to 15. */
  readonly abiVersion: number;

  /** @internal Use Sxml.loadCodeLanguage(). */
  constructor(module: Sxml, language: C.SourceCodeLanguage, name: string, abiVersion: number) {
    this.module = module;
    this.language = language;
    this.name = name;
    this.abiVersion = abiVersion;
  }
}

/** Loads and instantiates sxml.wasm. */
export async function load(options: LoadOptions = {}): Promise<Sxml> {
  const module = await compileModule(options.wasm ?? new URL('./sxml.wasm', import.meta.url));
  let sxml: Sxml | undefined;
  let memory: WebAssembly.Memory | undefined;
  const instance = await WebAssembly.instantiate(module, {
    wasi_snapshot_preview1: wasiImports(module, () => {
      if (memory === undefined) {
        throw new Error('sxml.wasm called WASI before it was instantiated');
      }
      return memory;
    }),
    sxml_call: {
      upcall: (target: number, callback: number, frame: number): void =>
        sxml?.core.upcall(target, callback, frame),
    },
  });
  const exports = instance.exports as unknown as Exports;
  if (typeof exports.sxml_call !== 'function') {
    // A module of an older package, which called core through a shim.
    throw new Error('sxml: this module is not the package\'s sxml.wasm');
  }
  memory = exports.memory;
  exports._initialize();
  sxml = new Sxml(exports);
  if (sxml.features.includes('uca-collation') && options.collationData !== false) {
    if (options.collationData === undefined) {
      // The package's copy; without it the feature falls back (D213).
      sxml.collationData = await readBytes(new URL('./allkeys.txt', import.meta.url)).catch(
        () => undefined,
      );
    } else {
      sxml.collationData = await readBytes(options.collationData);
    }
  }
  return sxml;
}

/** The bytes of a URL, a path or a buffer. */
async function readBytes(source: string | URL | BufferSource): Promise<Uint8Array> {
  if (source instanceof ArrayBuffer) {
    return new Uint8Array(source);
  }
  if (ArrayBuffer.isView(source)) {
    return new Uint8Array(source.buffer, source.byteOffset, source.byteLength);
  }
  const url = source instanceof URL ? source : new URL(source, import.meta.url);
  if (url.protocol === 'file:') {
    const { readFile } = await import('node:fs/promises');
    return new Uint8Array(await readFile(url));
  }
  const response = await fetch(url);
  if (!response.ok) {
    throw new Error(`sxml: cannot fetch ${url.href} (${response.status})`);
  }
  return new Uint8Array(await response.arrayBuffer());
}

async function compileModule(source: WasmSource): Promise<WebAssembly.Module> {
  if (source instanceof WebAssembly.Module) {
    return source;
  }
  if (source instanceof ArrayBuffer || ArrayBuffer.isView(source)) {
    return WebAssembly.compile(source);
  }
  if (typeof source === 'string' || source instanceof URL) {
    const url = source instanceof URL ? source : new URL(source, import.meta.url);
    if (url.protocol === 'file:') {
      // Node.js: fetch() does not read files.
      const { readFile } = await import('node:fs/promises');
      return WebAssembly.compile(await readFile(url));
    }
    return compileResponse(fetch(url));
  }
  return compileResponse(source);
}

async function compileResponse(response: Response | PromiseLike<Response>): Promise<WebAssembly.Module> {
  const resolved = await response;
  if (!resolved.ok) {
    throw new Error(`sxml: cannot fetch sxml.wasm (${resolved.status})`);
  }
  return WebAssembly.compile(await resolved.arrayBuffer());
}

// --------------------------------------------------------------- Processor

/** A processor (include/sxml/processor.h): its name pool, types and items.
 *  Values and expressions belong to the processor that made them. */
export class Processor {
  private readonly state: ProcessorState;

  /** @internal Use Sxml.createProcessor(). */
  constructor(state: ProcessorState) {
    this.state = state;
  }

  /** Parses an XML document and returns its document node. */
  parse(xml: string | Uint8Array, options: { uri?: string } = {}): Value {
    const core = this.enter();
    return this.adopt(core.parse(xml, options.uri ?? ''));
  }

  /** Compiles an XPath 4.0 expression, for evaluating it many times. */
  compile(expression: string, options: CompileOptions = {}): XPathExpression {
    const core = this.enter();
    const variables = options.variables ?? [];
    return new XPathExpression(
      this,
      core.compile(expression, variables, options.namespaces, options.baseUri ?? ''),
      variables,
    );
  }

  /** Compiles and evaluates an expression once; the variables are those
   *  options.variables names. */
  evaluate(expression: string, options: StaticOptions & EvaluateOptions = {}): Value {
    const compiled = this.compile(expression, {
      ...options,
      variables: Object.keys(options.variables ?? {}),
    });
    try {
      return compiled.evaluate(options);
    } finally {
      compiled.dispose();
    }
  }

  /** Compiles an XQuery 4.0 main module, with the library modules it
   *  imports (the resolver is asked for them, kind 'xquery-module'), for
   *  evaluating it many times. */
  compileQuery(query: string, options: QueryCompileOptions = {}): XQuery {
    const core = this.enter();
    return new XQuery(this, compileQuery(core, query, options.namespaces, options.baseUri ?? ''));
  }

  /** Compiles an XSLT 4.0 stylesheet, with the modules it includes and
   *  imports (kind 'xslt-module') and the packages it uses (kind
   *  'xslt-package'), for running it many times. A stylesheet with errors
   *  throws a SchemaError with every error as its reports (codes with
   *  their prefix, such as 'err:XPST0003'). */
  compileStylesheet(stylesheet: string | Uint8Array, options: StylesheetCompileOptions = {}): Stylesheet {
    const core = this.enter();
    const made: Value[] = [];
    const reports: SchemaReport[] = [];
    try {
      const parameters = this.inputs(options.staticParameters, made);
      return new Stylesheet(this, compileStylesheet(core, stylesheet, options.baseUri ?? '', parameters, reports));
    } catch (failure) {
      // Every error of the compilation (D320), on the exception.
      throw failure instanceof SxmlError && reports.length > 0 ? new SchemaError(failure, reports) : failure;
    } finally {
      for (const value of made) {
        value.dispose();
      }
    }
  }

  /** Compiles an XSD 1.1 schema from one or more schema documents (a
   *  string is a document's text), with every document they include,
   *  import, redefine or override (the resolver is asked, kind
   *  'schema-document'). Throws a SchemaError with every report when the
   *  schema has errors. */
  compileSchema(
    documents: string | SchemaDocument | (string | SchemaDocument)[],
    options: SchemaCompileOptions = {},
  ): Schema {
    const core = this.enter();
    const list = (Array.isArray(documents) ? documents : [documents]).map((document) =>
      typeof document === 'string' ? { text: document, uri: '' } : { text: document.text, uri: document.uri ?? '' },
    );
    const reports: SchemaReport[] = [];
    try {
      return new Schema(this, compileSchema(core, list, options.baseUri ?? '', reports));
    } catch (failure) {
      throw failure instanceof SxmlError ? new SchemaError(failure, reports) : failure;
    }
  }

  /** Compiles a Schematron schema (ISO/IEC 19757-3:2025) from its text or
   *  its URI (the resolver is asked, kind 'xml-document', for it and for
   *  the documents its include and extends href name), for the phase
   *  options.phase names (an id, '#ALL', '#ANY', or '#DEFAULT', the
   *  default) with the schema parameters options.parameters gives. Throws a
   *  SchemaError with every error when it does not compile (codes such as
   *  'schematron:syntax', 'err:XPST0003'). */
  compileSchematron(schema: string | SchemaDocument, options: SchematronCompileOptions = {}): Schematron {
    const core = this.enter();
    const { text, uri } = typeof schema === 'string' ? { text: schema, uri: '' } : schema;
    const reports: SchemaReport[] = [];
    let compiled: CoreSchematron;
    try {
      compiled = compileSchematron(
        core,
        text,
        uri ?? '',
        options.baseUri ?? '',
        options.phase ?? '',
        Object.entries(options.parameters ?? {}),
        reports,
      );
    } catch (failure) {
      throw failure instanceof SxmlError
        ? new SchemaError(failure, reports.filter((report) => !isSchematronWarning(report)))
        : failure;
    }
    return new Schematron(this, compiled, reports.filter(isSchematronWarning));
  }

  /** Validates a `.sxmlc` container header and CRC-32 checksum and returns its metadata. */
  inspectProgram(image: Uint8Array): ProgramInfo {
    this.enter();
    return this.state.module.inspectProgram(image);
  }

  /** Reads only `fast.xml` from a `.fast` bundle without loading payloads. */
  inspectBundle(archive: Uint8Array): Bundle {
    this.enter();
    return this.state.module.inspectBundle(archive);
  }

  /** Opens a `.fast` SXML application bundle. */
  openBundle(archive: Uint8Array, options?: BundleOpenOptions): Bundle {
    this.enter();
    return this.state.module.openBundle(archive, options);
  }

  /** Mounts `bundle` as this processor's primary resource resolver, or
   *  unmounts with `null`: resources are asked of the bundle first, then
   *  of the processor's resolver. Keep the bundle open while it is
   *  mounted. */
  mountBundle(bundle: Bundle | null): void {
    const core = this.enter();
    core.mount(bundle === null ? 0 : bundle.handle().bundle);
    this.state.mountedBundle = bundle ?? undefined;
  }

  /**
   * Temporarily mounts `bundle` (or opens raw `.fast` bytes), executes its
   * entrypoint (or `options.entryUri`), restores any previously mounted bundle,
   * and returns the resulting XDM `Value`. Supports XPath, XQuery, and XSLT
   * entrypoints; for Schematron validation, mount the bundle and call
   * `loadSchematron(bundle.readEntry(uri))`.
   */
  runBundle(bundle: Bundle | Uint8Array, options: BundleRunOptions = {}): Value {
    if (bundle instanceof Uint8Array) {
      const opened = this.openBundle(bundle);
      try {
        return this.runBundle(opened, options);
      } finally {
        opened.dispose();
      }
    }
    const core = this.enter();
    const opened = bundle.handle();
    const named = options.entryUri ?? '';
    const target = named === '' ? bundle.info.entrypointUri : named;
    if (target === '') {
      throw plainError(CORE_ENUM.Status.INVALID_ARGUMENT, 'bundle has no entrypoint URI; pass entryUri');
    }
    const index = bundle.findUri(target);
    if (index === null) {
      throw plainError(CORE_ENUM.Status.INDEX_OUT_OF_RANGE, 'bundle entry URI not found');
    }
    if (bundle.entries[index]?.isLoaded !== true) {
      throw plainError(CORE_ENUM.Status.INVALID_ARGUMENT, 'bundle entry payload is not loaded');
    }
    const previous = core.mountedBundle;
    const made: Value[] = [];
    const messages: CoreMessage[] = [];
    const updates: CoreUpdate[] = [];
    const documents: CoreResultDocument[] = [];
    // Its imports, includes and documents come from the bundle first.
    core.mount(opened.bundle);
    try {
      const program = bundleProgram(core, opened, named);
      if (typeof program === 'number') {
        throw plainError(program, 'bundle entry is not a runnable XPath, XQuery, or XSLT program');
      }
      const compiled = program.program;
      if (compiled === undefined) {
        throw plainError(
          CORE_ENUM.Status.INVALID_ARGUMENT,
          'Schematron bundle entries return a validation report; use mountBundle and loadSchematron',
        );
      }
      try {
        const context = options.context === undefined ? undefined : this.input(options.context, made).sequence();
        if (compiled instanceof CoreExpression) {
          const names = core.calling((call) => compiled.variableNames.map((name) => core.nameText(call, name)));
          const variables = options.variables ?? {};
          const values = names.map((name) =>
            Object.hasOwn(variables, name) ? this.input(variables[name] as Input, made).sequence() : undefined,
          );
          return this.adopt(core.evaluate(compiled, context, values));
        }
        if (compiled instanceof CoreQuery) {
          const variables = this.inputs(options.variables, made);
          return this.adopt(evaluateQuery(core, compiled, context, variables, false, messages, updates));
        }
        const inputs: CoreTransformInputs = {
          context,
          selection: context,
          stylesheetParameters: this.inputs(options.variables, made),
          templateParameters: [],
          tunnelParameters: [],
          arguments: [],
          modeName: undefined,
          templateName: undefined,
          functionName: undefined,
          baseOutputUri: '',
          serializationOptions: undefined,
          invocationKind: CORE_ENUM.XsltInvocationKind.APPLY_TEMPLATES,
          delivery: CORE_ENUM.XsltResultDelivery.RAW,
          resultDocumentDelivery: CORE_ENUM.XsltResultDelivery.RAW,
          selectsUnnamedMode: false,
          streamedSourceUri: undefined,
          writesDocuments: false,
        };
        return this.adopt(transform(core, compiled as CoreStylesheet, inputs, undefined, messages, documents)[0]);
      } finally {
        compiled.release();
      }
    } finally {
      core.mount(previous);
      for (const value of made) {
        value.dispose();
      }
      for (const update of updates) {
        if (update.kind === 'updated-tree') {
          update.original.release();
          update.updated.release();
        } else {
          update.node.release();
          update.parameters?.release();
        }
      }
      for (const document of documents) {
        document.value?.release();
      }
    }
  }

  /** Packages entries into a `.fast` SXML application bundle. */
  writeBundle(request: BundleWriteRequest): Uint8Array {
    const core = this.enter();
    const index = (list: readonly string[], name: string): number => Math.max(list.indexOf(name), 0);
    return writeBundle(core, {
      compression: index(BUNDLE_COMPRESSIONS, request.compression ?? 'gzip'),
      name: request.name ?? '',
      baseUri: request.baseUri ?? '',
      entrypointUri: request.entrypointUri ?? '',
      entrypointLanguage: index(PROGRAM_LANGUAGES, request.entrypointLanguage ?? 'none'),
      entries: request.entries.map((entry) => ({
        path: entry.path,
        uri: entry.uri,
        mediaType: entry.mediaType ?? '',
        phase: entry.phase ?? '',
        kind: index(BUNDLE_ENTRY_KINDS, entry.kind),
        encoding: index(BUNDLE_ENTRY_ENCODINGS, entry.encoding ?? 'raw'),
        content: entry.content,
      })),
    });
  }

  /** Loads a precompiled XPath 4.0 expression from a `.sxmlc` container image. */
  loadExpression(image: Uint8Array): XPathExpression {
    const core = this.enterWithImage(image);
    const [expression, variables] = loadExpression(core, image);
    return new XPathExpression(this, expression, variables);
  }

  /** Loads a precompiled XQuery 4.0 main module from a `.sxmlc` container image. */
  loadQuery(image: Uint8Array): XQuery {
    return new XQuery(this, loadQuery(this.enterWithImage(image), image));
  }

  /** Loads a precompiled XSLT 4.0 stylesheet from a `.sxmlc` container image. */
  loadStylesheet(image: Uint8Array): Stylesheet {
    return new Stylesheet(this, loadStylesheet(this.enterWithImage(image), image));
  }

  /** Loads a precompiled ISO Schematron schema from a `.sxmlc` container image. */
  loadSchematron(image: Uint8Array): Schematron {
    return new Schematron(this, loadSchematron(this.enterWithImage(image), image), []);
  }

  /** @internal Saves a program as .sxmlc: its bytes, or into sink. */
  saveProgram(program: CoreProgram, sink: OutputSink | undefined): Uint8Array {
    const core = this.enter();
    const router = sink === undefined ? undefined : new OutputRouter(sink);
    return finishing(router, () => saveProgram(core, program, this.chunked(router)));
  }

  /** @internal Disassembles a program: its text, or into sink. */
  disassembleProgram(program: CoreProgram, options: DisassembleOptions = {}, sink?: OutputSink): string {
    const formatName = options.format ?? 'text';
    const format = PROGRAM_DISASSEMBLY_FORMATS.indexOf(formatName);
    if (format < 0) {
      throw new RangeError(`sxml: unknown disassembly format '${String(formatName)}'`);
    }
    const functionIndex = options.functionIndex ?? 0;
    if (!Number.isInteger(functionIndex) || functionIndex < 0 || functionIndex > 0xffffffff) {
      throw new RangeError('sxml: functionIndex must be a non-negative 32-bit integer');
    }
    const core = this.enter();
    const router = sink === undefined ? undefined : new OutputRouter(sink);
    const bytes = finishing(router, () =>
      disassembleProgram(
        core,
        program,
        {
          format,
          omitSourceLocations: options.omitSourceLocations === true,
          omitConstants: options.omitConstants === true,
          functionIndex,
        },
        this.chunked(router),
      ),
    );
    return decoder.decode(bytes);
  }

  /** Converts JSON-like data to a value (see JsonData). */
  value(data: Input): Value {
    if (data instanceof Value) {
      return data;
    }
    const core = this.enter();
    if (typeof data === 'string') {
      return this.adopt(core.string(data));
    }
    const text = core.string(JSON.stringify(data));
    try {
      const state = this.state;
      state.jsonExpression ??= core.compile('parse-json($json)', ['json'], undefined, '');
      return this.adopt(core.evaluate(state.jsonExpression, undefined, [text.sequence]));
    } finally {
      text.release();
    }
  }

  /** Serializes a value: by the adaptive method without options, else as
   *  fn:serialize with them (method xml unless they name another). */
  serialize(value: Value, options?: SerializationOptions): string {
    this.enter();
    this.check(value);
    const optionsValue = this.serializationOptions(options);
    try {
      return this.serializeWith(value, optionsValue);
    } finally {
      optionsValue?.dispose();
    }
  }

  /** Serializes a value as serialize() does, writing the output to sink a
   *  chunk at a time instead of returning it (D294). */
  serializeTo(value: Value, sink: OutputSink, options?: SerializationOptions): void {
    this.enter();
    this.check(value);
    const optionsValue = this.serializationOptions(options);
    try {
      this.serializeWith(value, optionsValue, sink);
    } finally {
      optionsValue?.dispose();
    }
  }

  /** Encodes a document or element node as an EXI stream (Efficient XML
   *  Interchange 1.0) with options: by default bit-packed, with the
   *  built-in grammars, keeping elements, attributes and text only. Throws
   *  a TypeError or RangeError for options it does not take, and an
   *  SxmlError for a value that is not one document or element node or
   *  content the options cannot represent. */
  encodeExi(node: Value, options: ExiOptions = {}): Uint8Array {
    this.check(node);
    const exi = exiOptions(options, this.exiSchema(options));
    const names = options.selfContainedElements ?? [];
    if (!Array.isArray(names) || names.some((name) => typeof name !== 'string')) {
      throw new TypeError('sxml: the EXI option selfContainedElements is not an array of strings');
    }
    const encoding: CoreExiEncoding = {
      includesCookie: exiFlag('includeCookie', options.includeCookie),
      includesOptions: exiFlag('includeOptions', options.includeOptions),
      isCanonical: exiFlag('canonical', options.canonical),
      includesSchemaIdentifier: exiFlag('includeSchemaId', options.includeSchemaId),
      omitsOptionsDocument: exiFlag('omitOptionsDocument', options.omitOptionsDocument),
      usesUtcTime: exiFlag('utcTime', options.utcTime),
      selfContainedElements: names,
    };
    const core = this.enter();
    return encodeExi(core, node.sequence(), exi, encoding);
  }

  /** Decodes an EXI stream into a new document and returns its document
   *  node, as parse() does for XML text. options are those the stream was
   *  encoded with, needed when its header does not carry them;
   *  options.uri is the document URI. A stream that is not EXI throws an
   *  SxmlError with status 'MALFORMED_INPUT'. */
  parseExi(stream: Uint8Array, options: ExiOptions & { uri?: string } = {}): Value {
    const exi = exiOptions(options, this.exiSchema(options));
    const core = this.enter();
    return this.adopt(parseExi(core, stream, options.uri ?? '', exi));
  }

  /** Releases the processor and every value and expression made with it. */
  dispose(): void {
    this.state.module.untrack(this);
    this.state.destroy();
  }

  /** The allocations the processor holds, for leak checks in tests; after
   *  dispose(), those that were left when it was destroyed (0 unless the
   *  package or sxml leaked). */
  liveAllocationCount(): number {
    const core = this.state.core;
    return core === undefined ? this.state.leakedAllocationCount : core.liveAllocationCount;
  }

  // ----------------------------------------------------- For the package

  /** @internal Whether the processor has not been disposed. */
  get isOpen(): boolean {
    return this.state.core !== undefined;
  }

  /** @internal The processor over core, checked usable at the start of a
   *  call. */
  enter(): CoreProcessor {
    const core = this.state.core;
    if (core === undefined) {
      throw disposed('processor');
    }
    if (core.isInCallback) {
      throw new Error('sxml: a resolver, output sink or chunk source must not use its processor');
    }
    core.forgetCallbackFailure();
    return core;
  }

  /** @internal enter() for a call that loads image. */
  private enterWithImage(image: Uint8Array): CoreProcessor {
    if (!(image instanceof Uint8Array)) {
      throw new TypeError('sxml: image must be a Uint8Array');
    }
    return this.enter();
  }

  /** @internal Throws unless value belongs to this processor. */
  check(value: Value): void {
    if (value.processor !== this) {
      throw new Error('sxml: the value belongs to another processor');
    }
  }

  /** @internal Tracks what owner holds, so that disposing the processor
   *  releases it and the finalizer does when owner is unreachable. */
  track(owner: object, owned: CoreOwned): void {
    this.state.live.add(owned);
    this.state.module.track(owner, { state: this.state, owned });
  }

  /** @internal Releases what owner held. */
  release(owner: object, owned: CoreOwned): void {
    this.state.module.untrack(owner);
    this.state.release(owned);
  }

  /** @internal A value of this processor that holds value. */
  adopt(value: CoreValue): Value {
    return new Value(this, value);
  }

  /** @internal Evaluates a compiled expression. */
  evaluateWith(expression: CoreExpression, context: Value | undefined, values: readonly (Value | undefined)[]): Value {
    const core = this.enter();
    return this.adopt(core.evaluate(expression, context?.sequence(), values.map((value) => value?.sequence())));
  }

  /** @internal options as the map fn:serialize takes, keys in kebab
   *  case; undefined for none. */
  serializationOptions(options: SerializationOptions | undefined): Value | undefined {
    if (options === undefined) {
      return undefined;
    }
    const parameters: Record<string, JsonData> = {};
    for (const [key, parameter] of Object.entries(options)) {
      parameters[key.replace(/[A-Z]/g, (letter) => `-${letter.toLowerCase()}`)] = parameter;
    }
    return this.value(parameters);
  }

  /** @internal Serializes value with a map or element of parameters, or
   *  by the adaptive method without; to sink when given (the text is then
   *  ''). */
  serializeWith(value: Value, options: Value | undefined, sink?: OutputSink): string {
    const core = this.enter();
    const router = sink === undefined ? undefined : new OutputRouter(sink);
    const output = finishing(router, () => core.serialize(value.sequence(), options?.sequence(), this.chunked(router)));
    return decoder.decode(output);
  }

  /** @internal The chunked output of a call that writes to router's
   *  sinks; undefined without a router. */
  chunked(router: OutputRouter | undefined): ChunkedOutput | undefined {
    return router === undefined ? undefined : new ChunkedOutput(router, this.state.outputChunkByteCount);
  }

  /** @internal The compiled schema options.schema names, 0 for none. */
  private exiSchema(options: ExiOptions): number {
    const schema = options.schema;
    if (schema === undefined) {
      return 0;
    }
    if (!(schema instanceof Schema)) {
      throw new TypeError('sxml: the EXI option schema is not a Schema');
    }
    if (schema.processor !== this) {
      throw new Error('sxml: the schema belongs to another processor');
    }
    return schema.schema().schema;
  }

  /** @internal An input as a value of this processor; values it made are
   *  pushed to made, for the caller to dispose. */
  input(data: Input, made: Value[]): Value {
    if (data instanceof Value) {
      this.check(data);
      return data;
    }
    const value = this.value(data);
    made.push(value);
    return value;
  }

  /** @internal Names bound to inputs, as sequences of this processor;
   *  values it made are pushed to made. */
  inputs(bindings: Record<string, Input> | undefined, made: Value[]): [string, C.Sequence][] {
    return Object.entries(bindings ?? {}).map(([name, data]) => [name, this.input(data, made).sequence()]);
  }

  /** @internal Hands trace events to a callback. */
  deliverMessages(messages: readonly CoreMessage[], receive: ((message: Message) => void) | undefined): void {
    if (receive === undefined) {
      return;
    }
    for (const message of messages) {
      receive({ ...message });
    }
  }
}

// ------------------------------------------------------------ Expressions

/** A compiled XPath 4.0 expression (include/sxml/xpath.h). */
export class XPathExpression {
  readonly processor: Processor;
  /** The external variables, in the order compile() was given them. */
  readonly variables: readonly string[];
  private readonly handle: Handle<CoreExpression>;

  /** @internal Use Processor.compile(). */
  constructor(processor: Processor, expression: CoreExpression, variables: readonly string[]) {
    this.processor = processor;
    this.variables = [...variables];
    this.handle = new Handle(this, processor, expression, 'expression');
  }

  /** Evaluates the expression; the result is a new value. */
  evaluate(options: EvaluateOptions = {}): Value {
    const expression = this.handle.get();
    const made: Value[] = [];
    try {
      const convert = (input: Input | undefined): Value | undefined =>
        input === undefined ? undefined : this.processor.input(input, made);
      const bindings = options.variables ?? {};
      return this.processor.evaluateWith(
        expression,
        convert(options.context),
        this.variables.map((name) => (Object.hasOwn(bindings, name) ? convert(bindings[name]) : undefined)),
      );
    } finally {
      for (const value of made) {
        value.dispose();
      }
    }
  }

  /** Serializes this compiled XPath expression into a portable `.sxmlc` image. */
  save(): Uint8Array {
    return this.processor.saveProgram(this.handle.get(), undefined);
  }

  /** Streams this compiled XPath expression's `.sxmlc` container to `sink`. */
  saveTo(sink: OutputSink): void {
    this.processor.saveProgram(this.handle.get(), sink);
  }

  /** Disassembles this expression's linear register bytecode in text, JSON, or XML format. */
  disassemble(options?: DisassembleOptions): string {
    return this.processor.disassembleProgram(this.handle.get(), options);
  }

  /** Streams this expression's bytecode disassembly to `sink`. */
  disassembleTo(sink: OutputSink, options?: DisassembleOptions): void {
    this.processor.disassembleProgram(this.handle.get(), options, sink);
  }

  /** Returns the structured bytecode disassembly (functions, instructions, constants, globals). */
  inspectBytecode(options?: Omit<DisassembleOptions, 'format'>): ProgramDisassembly {
    return JSON.parse(this.disassemble({ ...options, format: 'json' })) as ProgramDisassembly;
  }

  dispose(): void {
    this.handle.dispose(this);
  }
}

// ---------------------------------------------------------------- XQuery

/** A compiled XQuery 4.0 main module (include/sxml/xquery.h).
 *  Processor.compileQuery makes it. */
export class XQuery {
  readonly processor: Processor;
  /** Whether its body is an updating expression (XQUF 3.0, 2.2): its
   *  result is then empty and its changes go to options.updates. */
  readonly isUpdating: boolean;
  private readonly handle: Handle<CoreQuery>;

  /** @internal Use Processor.compileQuery(). */
  constructor(processor: Processor, query: CoreQuery) {
    this.processor = processor;
    this.isUpdating = query.isUpdating;
    this.handle = new Handle(this, processor, query, 'query');
  }

  /** Evaluates the query; the result is a new value. */
  evaluate(options: QueryEvaluateOptions = {}): Value {
    const processor = this.processor;
    const core = processor.enter();
    const query = this.handle.get();
    const made: Value[] = [];
    const messages: CoreMessage[] = [];
    const updates: CoreUpdate[] = [];
    let value: Value | undefined;
    let failure: unknown;
    try {
      const context = options.context === undefined ? undefined : processor.input(options.context, made).sequence();
      const variables = processor.inputs(options.variables, made);
      value = processor.adopt(
        evaluateQuery(core, query, context, variables, options.updates?.putDocument !== undefined, messages, updates),
      );
    } catch (thrown) {
      failure = thrown;
    } finally {
      for (const made1 of made) {
        made1.dispose();
      }
    }
    processor.deliverMessages(messages, options.messages);
    deliverUpdates(processor, updates, options.updates);
    if (value === undefined) {
      throw failure;
    }
    return value;
  }

  /** Serializes a value with the serialization parameters the query's
   *  output declarations give (XQuery 4.0, 5.22: method xml unless they
   *  name another). Value.serialize(options) uses options instead. */
  serialize(value: Value): string {
    return this.serializeOutput(value, undefined);
  }

  /** Serializes a value as serialize() does, writing the output to sink a
   *  chunk at a time instead of returning it (D294). */
  serializeTo(value: Value, sink: OutputSink): void {
    this.serializeOutput(value, sink);
  }

  /** Evaluates the query and serializes its result as serialize() does. */
  run(options: QueryEvaluateOptions = {}): string {
    const result = this.evaluate(options);
    try {
      return this.serialize(result);
    } finally {
      result.dispose();
    }
  }

  /** Evaluates the query and writes its serialized result to sink a chunk
   *  at a time, as serializeTo() does (D294). */
  runTo(sink: OutputSink, options: QueryEvaluateOptions = {}): void {
    const result = this.evaluate(options);
    try {
      this.serializeTo(result, sink);
    } finally {
      result.dispose();
    }
  }

  private serializeOutput(value: Value, sink: OutputSink | undefined): string {
    const processor = this.processor;
    const core = processor.enter();
    processor.check(value);
    const query = this.handle.get();
    const router = sink === undefined ? undefined : new OutputRouter(sink);
    const output = finishing(router, () =>
      serializeQueryOutput(core, query, value.sequence(), processor.chunked(router)),
    );
    return decoder.decode(output);
  }

  /** Serializes this compiled XQuery module into a portable `.sxmlc` image. */
  save(): Uint8Array {
    return this.processor.saveProgram(this.handle.get(), undefined);
  }

  /** Streams this compiled XQuery module's `.sxmlc` container to `sink`. */
  saveTo(sink: OutputSink): void {
    this.processor.saveProgram(this.handle.get(), sink);
  }

  /** Disassembles this query's linear register bytecode in text, JSON, or XML format. */
  disassemble(options?: DisassembleOptions): string {
    return this.processor.disassembleProgram(this.handle.get(), options);
  }

  /** Streams this query's bytecode disassembly to `sink`. */
  disassembleTo(sink: OutputSink, options?: DisassembleOptions): void {
    this.processor.disassembleProgram(this.handle.get(), options, sink);
  }

  /** Returns the structured bytecode disassembly (functions, instructions, constants, globals). */
  inspectBytecode(options?: Omit<DisassembleOptions, 'format'>): ProgramDisassembly {
    return JSON.parse(this.disassemble({ ...options, format: 'json' })) as ProgramDisassembly;
  }

  dispose(): void {
    this.handle.dispose(this);
  }
}

/** Hands updated trees and stored documents to the sink; disposes what it
 *  does not take. */
function deliverUpdates(processor: Processor, updates: readonly CoreUpdate[], sink: UpdateSink | undefined): void {
  for (const update of updates) {
    if (update.kind === 'updated-tree') {
      const original = processor.adopt(update.original);
      const updated = processor.adopt(update.updated);
      if (sink?.updatedTree !== undefined) {
        sink.updatedTree({ original, updated });
      } else {
        original.dispose();
        updated.dispose();
      }
      continue;
    }
    const node = processor.adopt(update.node);
    const parameters = update.parameters === undefined ? undefined : processor.adopt(update.parameters);
    if (sink?.putDocument === undefined) {
      node.dispose();
      parameters?.dispose();
      continue;
    }
    // Without fn:put's $params, the node is serialized by method xml.
    const serialize = (to: OutputSink | undefined): string => {
      if (parameters !== undefined) {
        return processor.serializeWith(node, parameters, to);
      }
      const options = processor.value({});
      try {
        return processor.serializeWith(node, options, to);
      } finally {
        options.dispose();
      }
    };
    sink.putDocument({
      uri: update.uri,
      node,
      parameters,
      serialize: (): string => serialize(undefined),
      serializeTo: (to: OutputSink): void => {
        serialize(to);
      },
    });
  }
}

// ------------------------------------------------------------------ XSLT

/** A compiled XSLT 4.0 stylesheet (include/sxml/xslt.h).
 *  Processor.compileStylesheet makes it. */
export class Stylesheet {
  readonly processor: Processor;
  private readonly handle: Handle<CoreStylesheet>;

  /** @internal Use Processor.compileStylesheet(). */
  constructor(processor: Processor, stylesheet: CoreStylesheet) {
    this.processor = processor;
    this.handle = new Handle(this, processor, stylesheet, 'stylesheet');
  }

  /** Runs one transformation (XSLT 4.0, 2.3): applies templates to the
   *  source, or calls options.initialTemplate or options.initialFunction. */
  transform(options: TransformOptions = {}): TransformResult {
    const processor = this.processor;
    const delivery = options.delivery ?? 'serialized';
    const resultDocumentDelivery = options.resultDocumentDelivery ?? 'serialized';
    if (options.output !== undefined && delivery !== 'serialized') {
      throw new Error("sxml: TransformOptions.output needs delivery 'serialized'");
    }
    if (
      options.streamedSource !== undefined &&
      (options.source !== undefined || options.initialMatchSelection !== undefined)
    ) {
      throw new Error('sxml: TransformOptions.streamedSource is the initial match selection');
    }
    const core = processor.enter();
    const stylesheet = this.handle.get();
    // With a sink, the serialized results are written in chunks (D294).
    const writesDocuments = options.resultDocumentOutput !== undefined && resultDocumentDelivery === 'serialized';
    const router =
      options.output !== undefined || writesDocuments
        ? new OutputRouter(options.output, options.resultDocumentOutput)
        : undefined;
    const made: Value[] = [];
    const messages: CoreMessage[] = [];
    const documents: CoreResultDocument[] = [];
    let outcome: [Value, Uint8Array] | undefined;
    let failure: unknown;
    try {
      const input = (data: Input | undefined): C.Sequence | undefined =>
        data === undefined ? undefined : processor.input(data, made).sequence();
      const serialization = processor.serializationOptions(options.serialization);
      if (serialization !== undefined) {
        made.push(serialization);
      }
      const unnamedMode = options.initialMode === '#unnamed';
      const inputs: CoreTransformInputs = {
        context: input(options.source),
        selection: input(options.initialMatchSelection),
        stylesheetParameters: processor.inputs(options.parameters, made),
        templateParameters: processor.inputs(options.templateParameters, made),
        tunnelParameters: processor.inputs(options.tunnelParameters, made),
        arguments: (options.args ?? []).map((argument) => processor.input(argument, made).sequence()),
        modeName: unnamedMode || options.initialMode === '' ? undefined : options.initialMode,
        templateName: options.initialTemplate === '' ? undefined : options.initialTemplate,
        functionName: options.initialFunction === '' ? undefined : options.initialFunction,
        baseOutputUri: options.baseOutputUri ?? '',
        serializationOptions: serialization?.sequence(),
        invocationKind:
          options.initialFunction !== undefined
            ? CORE_ENUM.XsltInvocationKind.CALL_FUNCTION
            : options.initialTemplate !== undefined ||
                (options.source === undefined &&
                  options.initialMatchSelection === undefined &&
                  options.streamedSource === undefined)
              ? CORE_ENUM.XsltInvocationKind.CALL_TEMPLATE
              : CORE_ENUM.XsltInvocationKind.APPLY_TEMPLATES,
        delivery: RESULT_DELIVERIES[delivery],
        resultDocumentDelivery: RESULT_DELIVERIES[resultDocumentDelivery],
        selectsUnnamedMode: unnamedMode,
        streamedSourceUri: options.streamedSource,
        writesDocuments,
      };
      const [value, bytes] = transform(core, stylesheet, inputs, processor.chunked(router), messages, documents);
      outcome = [processor.adopt(value), bytes];
    } catch (thrown) {
      failure = thrown;
    } finally {
      for (const value of made) {
        value.dispose();
      }
    }
    // The sinks end with the call: aborted when it failed.
    if (router !== undefined) {
      try {
        router.finish(outcome === undefined, failure);
      } catch (thrown) {
        if (outcome !== undefined) {
          outcome[0].dispose();
          outcome = undefined;
          failure = thrown;
        }
      }
    }
    processor.deliverMessages(messages, options.messages);
    const resultDocuments: ResultDocument[] = (router?.gathered ?? []).map((document: GatheredDocument) => ({
      uri: document.uri,
      output: document.output,
      value: undefined,
    }));
    for (const document of documents) {
      resultDocuments.push({
        uri: document.uri,
        output: document.value === undefined ? document.text : undefined,
        value: document.value === undefined ? undefined : processor.adopt(document.value),
      });
    }
    if (outcome === undefined) {
      for (const document of resultDocuments) {
        document.value?.dispose();
      }
      throw failure;
    }
    const [value, bytes] = outcome;
    if (delivery === 'serialized') {
      value.dispose();
      const output =
        options.output !== undefined ? undefined : router !== undefined ? router.principalOutput() : decoder.decode(bytes);
      return { output, value: undefined, resultDocuments };
    }
    return { output: undefined, value, resultDocuments };
  }

  /** Serializes this compiled XSLT stylesheet into a portable `.sxmlc` image. */
  save(): Uint8Array {
    return this.processor.saveProgram(this.handle.get(), undefined);
  }

  /** Streams this compiled XSLT stylesheet's `.sxmlc` container to `sink`. */
  saveTo(sink: OutputSink): void {
    this.processor.saveProgram(this.handle.get(), sink);
  }

  /** Disassembles this stylesheet's linear register bytecode in text, JSON, or XML format. */
  disassemble(options?: DisassembleOptions): string {
    return this.processor.disassembleProgram(this.handle.get(), options);
  }

  /** Streams this stylesheet's bytecode disassembly to `sink`. */
  disassembleTo(sink: OutputSink, options?: DisassembleOptions): void {
    this.processor.disassembleProgram(this.handle.get(), options, sink);
  }

  /** Returns the structured bytecode disassembly (functions, instructions, constants, globals). */
  inspectBytecode(options?: Omit<DisassembleOptions, 'format'>): ProgramDisassembly {
    return JSON.parse(this.disassemble({ ...options, format: 'json' })) as ProgramDisassembly;
  }

  dispose(): void {
    this.handle.dispose(this);
  }
}

// ------------------------------------------------------------------- XSD

/** A Schematron compile report that is a warning, not an error: a known
 *  deviation of real rule sets, read as its authors mean it. */
function isSchematronWarning(report: SchemaReport): boolean {
  return report.code === 'schematron:compatibility';
}

/** A compiled XSD 1.1 schema (include/sxml/schema.h).
 *  Processor.compileSchema makes it. */
export class Schema {
  readonly processor: Processor;
  private readonly handle: Handle<CoreSchema>;

  /** @internal Use Processor.compileSchema(). */
  constructor(processor: Processor, schema: CoreSchema) {
    this.processor = processor;
    this.handle = new Handle(this, processor, schema, 'schema');
  }

  /** Validates a document (XSD 1.1 Part 1, 5.2): XML text, parsed and
   *  validated in one pass so that reports have its lines and columns, or
   *  a document or element node of this processor. An invalid document is
   *  not an exception: see the result's validity and reports. Text that
   *  is not well-formed throws, as Processor.parse does. */
  validate(input: Value | string | Uint8Array, options: ValidateOptions = {}): ValidationResult {
    const processor = this.processor;
    if (input instanceof Value) {
      processor.check(input);
    }
    const core = processor.enter();
    const reports: SchemaReport[] = [];
    const [validity, document] = validate(
      core,
      this.handle.get(),
      {
        node: input instanceof Value ? input.sequence() : undefined,
        text: input instanceof Value ? undefined : input,
        documentUri: options.uri ?? '',
        mode: options.mode === 'lax' ? CORE_ENUM.ValidationMode.LAX : CORE_ENUM.ValidationMode.STRICT,
        type: options.type === '' ? undefined : options.type,
      },
      reports,
    );
    return {
      validity: VALIDITIES[validity] ?? 'invalid',
      reports,
      document: document === undefined ? undefined : processor.adopt(document),
    };
  }

  dispose(): void {
    this.handle.dispose(this);
  }

  /** @internal The compiled schema, checked usable. */
  schema(): CoreSchema {
    return this.handle.get();
  }
}

// ------------------------------------------------------------ Schematron

/** A compiled Schematron schema (include/sxml/schematron.h).
 *  Processor.compileSchematron makes it. */
export class Schematron {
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
  private readonly handle: Handle<CoreSchematron>;

  /** @internal Use Processor.compileSchematron(). */
  constructor(processor: Processor, schematron: CoreSchematron, warnings: SchemaReport[]) {
    this.processor = processor;
    this.handle = new Handle(this, processor, schematron, 'schematron');
    const description = schematron.describe();
    this.title = description.title;
    this.schemaVersion = description.schemaVersion;
    this.schematronEdition = description.schematronEdition;
    this.queryBinding = description.queryBinding;
    this.phase = description.phase;
    this.warnings = Object.freeze(warnings);
  }

  /** Validates a document: XML text, parsed with its locations, or a node
   *  of this processor. Findings are not exceptions: see the result. A
   *  dynamic error in the rules, or text that is not well-formed, throws. */
  validate(input: Value | string | Uint8Array, options: SchematronValidateOptions = {}): SchematronResult {
    const processor = this.processor;
    if (input instanceof Value) {
      processor.check(input);
    }
    const core = processor.enter();
    return validateSchematron(
      core,
      this.handle.get(),
      input instanceof Value ? input.sequence() : undefined,
      input instanceof Value ? undefined : input,
      options.uri ?? '',
      options.firedRules === true,
      options.svrl === true,
    );
  }

  /** Serializes this compiled ISO Schematron schema into a portable `.sxmlc` image. */
  save(): Uint8Array {
    return this.processor.saveProgram(this.handle.get(), undefined);
  }

  /** Streams this compiled ISO Schematron schema's `.sxmlc` container to `sink`. */
  saveTo(sink: OutputSink): void {
    this.processor.saveProgram(this.handle.get(), sink);
  }

  /** Disassembles this schema's linear register bytecode in text, JSON, or XML format. */
  disassemble(options?: DisassembleOptions): string {
    return this.processor.disassembleProgram(this.handle.get(), options);
  }

  /** Streams this schema's bytecode disassembly to `sink`. */
  disassembleTo(sink: OutputSink, options?: DisassembleOptions): void {
    this.processor.disassembleProgram(this.handle.get(), options, sink);
  }

  /** Returns the structured bytecode disassembly (functions, instructions, constants, globals). */
  inspectBytecode(options?: Omit<DisassembleOptions, 'format'>): ProgramDisassembly {
    return JSON.parse(this.disassemble({ ...options, format: 'json' })) as ProgramDisassembly;
  }

  dispose(): void {
    this.handle.dispose(this);
  }
}

// ----------------------------------------------------------------- Values

/** An XDM value: a sequence of items in its processor (a parsed document,
 *  an evaluation's result). */
export class Value {
  readonly processor: Processor;
  private readonly handle: Handle<CoreValue>;

  /** @internal */
  constructor(processor: Processor, value: CoreValue) {
    this.processor = processor;
    this.handle = new Handle(this, processor, value, 'value');
  }

  /** @internal The sequence, checked usable. */
  sequence(): C.Sequence {
    return this.handle.get().sequence;
  }

  /** Serializes the value (Processor.serialize). */
  serialize(options?: SerializationOptions): string {
    return this.processor.serialize(this, options);
  }

  /** Serializes the value to sink a chunk at a time
   *  (Processor.serializeTo). */
  serializeTo(sink: OutputSink, options?: SerializationOptions): void {
    this.processor.serializeTo(this, sink, options);
  }

  /** The value by the adaptive method: items one per line, strings
   *  quoted, nodes as XML. */
  toString(): string {
    return this.processor.serialize(this);
  }

  dispose(): void {
    this.handle.dispose(this);
  }
}

/** An immutable multi-language SXML application bundle opened from `.fast`. */
export class Bundle {
  /** Top-level metadata read from `fast.xml`. */
  readonly info: BundleInfo;
  /** Ordered entry metadata declared in `fast.xml`. */
  readonly entries: readonly BundleEntryInfo[];
  private readonly module: Sxml;
  private opened: CoreBundle | undefined;

  /** @internal Use Sxml.openBundle(). */
  constructor(module: Sxml, opened: CoreBundle, info: BundleInfo, entries: BundleEntryInfo[]) {
    this.module = module;
    this.opened = opened;
    this.info = Object.freeze({ ...info });
    this.entries = Object.freeze(entries.map((entry) => Object.freeze({ ...entry })));
  }

  /** @internal The opened bundle, checked usable. */
  handle(): CoreBundle {
    if (this.opened === undefined) {
      throw disposed('bundle');
    }
    return this.opened;
  }

  /** Looks up a logical URI and returns its zero-based entry index, or `null` when absent. */
  findUri(uri: string): number | null {
    return this.handle().find(uri) ?? null;
  }

  /** Returns a copy of the loaded payload bytes for an entry index or logical URI. */
  readEntry(indexOrUri: number | string): Uint8Array {
    const opened = this.handle();
    const index = typeof indexOrUri === 'string' ? opened.find(indexOrUri) : indexOrUri;
    if (index === undefined || !Number.isInteger(index) || index < 0 || index >= this.entries.length) {
      throw new RangeError(`sxml: bundle entry not found: ${String(indexOrUri)}`);
    }
    if (this.entries[index]?.isLoaded !== true) {
      throw new Error(`sxml: bundle entry ${index} was not loaded (opened in inspect-only mode)`);
    }
    const bytes = opened.read(index);
    if (typeof bytes === 'number') {
      throw plainError(bytes, 'bundle entry payload is not loaded or out of range');
    }
    return bytes;
  }

  /** Releases the bundle and all loaded entry buffers. */
  dispose(): void {
    const opened = this.opened;
    if (opened !== undefined) {
      this.opened = undefined;
      this.module.releaseBundle(this, opened);
    }
  }
}
