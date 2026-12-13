import { type CoreStruct, type CoreType } from './core.ts';
import { Core, CoreArena } from './core-call.ts';
import * as C from './core-types.ts';
import { type ChunkSource, type OutputRouter } from './stream.ts';
/** The URI the uca-collation feature asks for its DUCET by. */
export declare const ducet_uri = "http://www.unicode.org/Public/UCA/16.0.0/allkeys.txt";
/** The name of an sxml_status, such as 'DYNAMIC_ERROR'. */
export declare function statusName(status: number): string;
/** A failure as the binding throws it: SxmlError's fields. */
export interface CoreFailure {
    status: string;
    codeNamespaceUri: string;
    codeLocalName: string;
    codePrefix: string;
    description: string;
    sourceName: string;
    lineNumber: number;
    columnNumber: number;
}
/** A resource request as the binding's resolver sees it. */
export interface CoreResourceRequest {
    kind: number;
    uriReference: string;
    absoluteUri: string;
}
/** What a resolver answers: text, bytes, a chunk source, or none. */
export type CoreAnswer = string | Uint8Array | ChunkSource | null | undefined;
/** What the processor is made with. */
export interface CoreProcessorConfiguration {
    resolver: ((request: CoreResourceRequest) => CoreAnswer) | undefined;
    /** The optional features to configure, by name. */
    features: readonly string[];
    collationData: () => Uint8Array | undefined;
    failingAllocationNumber: number;
    /** sxml_source_location_policy. */
    locations: number;
    /** 0 for sxml's default. */
    stepLimit: number;
    /** An sxml_source_code_language_view the caller keeps; 0 for none. */
    codeLanguages: number;
    /** Makes the binding's error of a failure. */
    error: (failure: CoreFailure) => Error;
}
/** Something a processor made that is released once: a value, a compiled
 *  expression, query, stylesheet or schema. */
export interface CoreOwned {
    release(): void;
}
/** A value: a sequence the binding owns, in memory of its own, released
 *  with sxml_sequence_release. */
export declare class CoreValue implements CoreOwned {
    readonly sequence: C.Sequence;
    private readonly core;
    constructor(core: CoreProcessor, sequence: C.Sequence);
    release(): void;
}
/** A compiled XPath expression and the names of its external variables,
 *  interned, in the order compile was given them. */
export declare class CoreExpression implements CoreOwned {
    readonly expression: number;
    readonly variableNames: readonly number[];
    private readonly core;
    constructor(core: CoreProcessor, expression: number, variableNames: readonly number[]);
    release(): void;
}
/** One call into core: the memory of its frames and requests, freed when
 *  the call ends, and the error record core fills when it fails. */
export declare class CoreCall {
    readonly core: CoreProcessor;
    readonly arena: CoreArena;
    readonly record: C.ErrorRecord;
    constructor(core: CoreProcessor);
    /** Throws the failure of a call that returned status, unless OK. */
    check(status: number): void;
    /** A pointer-sized slot for a function's out parameter: its address. */
    slot(): number;
    /** The pointer a function wrote into a slot. */
    read(slot: number): number;
    close(): void;
}
export declare class CoreProcessor {
    readonly core: Core;
    /** Memory that lives as long as the processor: its allocator, its
     *  resolver's target and what core keeps a pointer to. */
    readonly memory: CoreArena;
    private readonly configuration;
    private countingAllocator;
    readonly allocator: C.Allocator;
    private readonly resolverTarget;
    processor: number;
    itemHeap: number;
    namePool: number;
    private parameterReader;
    private outputBuffer;
    /** The chunk sources the resolver delivered, by the reader state core
     *  hands back: the target's address. */
    private readonly readers;
    /** The answers core borrows until it releases them, by the address of
     *  their content, which is malloc's. */
    private readonly answers;
    /** Why the resolver had no answer, which core borrows. */
    private readonly noAnswer;
    /** The resolver of the mounted bundle, asked before the binding's; 0
     *  while none is mounted. */
    private bundleResolver;
    /** bundleResolver as the interface core made of it. */
    private readonly bundleInterface;
    /** The sxml_bundle mounted now: 0 for none. */
    mountedBundle: number;
    /** How many callbacks run now, one inside another: while any does, the
     *  processor must not be used (D71). */
    private callbackDepth;
    /** What a callback threw during the current call; rethrown after it. */
    callbackFailure: unknown;
    private hasCallbackFailure;
    constructor(core: Core, configuration: CoreProcessorConfiguration);
    /** The pointer at address in the module's memory. */
    private pointer;
    /** The features named, in the order of sxml_all_optional_features, as
     *  an array of sxml_optional_feature in memory and its count. */
    private selectedFeatures;
    /** The allocations not yet released. */
    get liveAllocationCount(): number;
    /** Forgets the error last raised, which the error record of a failed
     *  call refers to. */
    clearRaisedError(): void;
    releaseSequence(sequence: C.Sequence): void;
    /** Destroys the processor and returns how many allocations it left. */
    destroy(): number;
    /** Destroys what the constructor made, in reverse; returns the
     *  allocations left. */
    private destroyParts;
    /** Whether a callback runs now. */
    get isInCallback(): boolean;
    /** Runs body as a callback of a call: the processor refuses to be used,
     *  and what body throws is kept for the call to rethrow. Returns the
     *  status the callback answers core with. */
    callback(body: () => void): number;
    /** Forgets a callback failure kept from an earlier call. */
    forgetCallbackFailure(): void;
    /** Answers the resolver's callbacks: resolve and release. */
    private answer;
    /** Mounts bundle, an sxml_bundle, as the resolver asked first, or
     *  unmounts when 0. The caller keeps the bundle open while it is
     *  mounted. */
    mount(bundle: number): void;
    private resolve;
    /** Hands core a byte reader over reader, released with the resource. */
    private deliverReader;
    /** The failure of a call that returned status: what a callback threw,
     *  else the error record holds, as the shim flattened it. Clears the
     *  raised error afterwards, since the error holds copies. */
    failure(status: number, record: C.ErrorRecord | undefined): unknown;
    /** The binding's error of a status with a description and no code. */
    error(status: number, description: string): Error;
    /** Runs body as one call: its memory and error record. */
    calling<R>(body: (call: CoreCall) => R): R;
    /** The namespace URI's identifier in the name pool. */
    internNamespaceUri(call: CoreCall, namespaceUri: string): number;
    /** The expanded name's identifier in the name pool. */
    internName(call: CoreCall, namespaceUri: string, localName: string): number;
    /** An NCName or Q{uri}local, interned. */
    internQName(call: CoreCall, name: string): number;
    /** The namespace URI ('' for none) and local name of an interned name. */
    nameParts(call: CoreCall, name: number): [string, string];
    /** An interned name as an NCName or Q{uri}local. */
    nameText(call: CoreCall, name: number): string;
    /** namespaces, prefix to URI, as an array of sxml_namespace_binding in
     *  the call's memory: its address and count. */
    namespaceBindings(call: CoreCall, namespaces: Readonly<Record<string, string>> | undefined): [number, number];
    /** bindings, name (NCName or Q{uri}local) or interned name to value, as
     *  an array of sxml_variable_binding in the call's memory: its address
     *  and count. A name without a local name is refused. */
    variableBindings(call: CoreCall, bindings: Iterable<[string | number, C.Sequence]>): [number, number];
    /** A value that owns sequence, copied into memory of its own. */
    value(sequence: C.Sequence): CoreValue;
    /** A value of its own of sequence, which core lends for a call. */
    retained(call: CoreCall, sequence: C.Sequence): CoreValue;
    /** A value of its own of item, which core lends for a call. */
    retainedItem(call: CoreCall, item: C.Item): CoreValue;
    /** Whether sequence has no items; a failure to read it is thrown. */
    isEmpty(call: CoreCall, sequence: C.Sequence): boolean;
    /** The value of one item, which it takes over. */
    valueOf(call: CoreCall, item: C.Item): CoreValue;
    /** Parses an XML document (include/sxml/xml.h) into its document node. */
    parse(xml: string | Uint8Array, uri: string): CoreValue;
    /** An xs:string. Refuses a character that is not an XML 1.1 character
     *  (production [2] Char, as fn:codepoints-to-string reads it in F&O
     *  4.0): U+0000, U+FFFE or U+FFFF. */
    string(text: string): CoreValue;
    builtinType(arena: CoreArena, type: number): C.TypeIdentifier;
    /** Compiles an XPath 4.0 expression whose external variables, of type
     *  item()*, are variables (NCNames or Q{uri}local). */
    compile(expression: string, variables: readonly string[], namespaces: Readonly<Record<string, string>> | undefined, baseUri: string): CoreExpression;
    /** Evaluates expression: context undefined for an absent focus; an
     *  undefined value leaves its variable unbound (XPDY0002). */
    evaluate(expression: CoreExpression, context: C.Sequence | undefined, values: readonly (C.Sequence | undefined)[]): CoreValue;
    /** Serializes value (Serialization 4.0): by the adaptive method without
     *  options, else as fn:serialize does with them (method xml unless they
     *  name another). Returns the bytes, or, with output, writes them there
     *  in chunks and returns none. */
    serialize(value: C.Sequence, options: C.Sequence | undefined, output: ChunkedOutput | undefined): Uint8Array;
    /** Reads options, a map or an output:serialization-parameters element as
     *  fn:serialize takes them, into parameters; returns the status. */
    readSerializationParameters(call: CoreCall, options: C.Sequence, parameters: C.SerializationParameters): number;
    /** Runs body with an output stream: the processor's output buffer
     *  without output, whose bytes it returns; else a stream that hands
     *  output the bytes, which it flushes at the end. Throws the call's
     *  failure. */
    writing(call: CoreCall, output: ChunkedOutput | undefined, body: (stream: C.OutputStream) => number): Uint8Array;
    /** An output stream whose writes go to write, as callbacks of the call;
     *  its target lives as long as arena. */
    stream(arena: CoreArena, write: (bytes: Uint8Array) => void): C.OutputStream;
    /** A trace sink that adds each trace event to results as a message:
     *  xsl:message and failed xsl:assert written by the text method, as sxml
     *  transform writes them (XSLT 4.0, 23.1), fn:trace and fn:message by
     *  the adaptive method, the label in code. A message that cannot be
     *  written is kept as far as it goes; the call goes on. */
    traceSink(call: CoreCall, results: CoreMessage[]): C.TraceSink;
}
/** A trace event as the binding hands it on. */
export interface CoreMessage {
    text: string;
    code: string;
    isTerminating: boolean;
    sourceName: string;
    lineNumber: number;
    columnNumber: number;
}
/** Splits an NCName or Q{uri}local into namespace URI and local name. */
export declare function splitName(name: string): [string, string];
/** Gathers a call's output into chunks of capacity bytes for an
 *  OutputRouter: the per-binding output chunking of D343. */
export declare class ChunkedOutput {
    private readonly router;
    private readonly chunk;
    private count;
    constructor(router: OutputRouter, capacity: number);
    write(bytes: Uint8Array): void;
    /** Hands on the bytes gathered, if any. */
    flush(): void;
    /** A result document opened (with its URI) or closed: the bytes gathered
     *  go first, or are dropped when the document was abandoned. */
    mark(kind: number, uri: string, isAbandoned: boolean): void;
}
export type { CoreStruct, CoreType };
