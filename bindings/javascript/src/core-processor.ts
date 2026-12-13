/*
 * A processor over core alone (D342, D343): everything the host shim did
 * for a processor, written in TypeScript over sxml_call. It owns a
 * counting allocator, the core processor, the resolver core calls back,
 * and the memory those keep; values are owned sequences; a failure is the
 * error record core filled, read into an SxmlError.
 *
 * A processor runs one call at a time; the resolver, a byte reader and an
 * output stream run inside a call, synchronously.
 */
import { type CoreStruct, type CoreType } from './core.ts';
import { Core, CoreArena } from './core-call.ts';
import * as C from './core-types.ts';
import { CORE_CALLBACK, CORE_ENUM, CORE_OPERATIONS } from './core-types.ts';
import { ChunkReader, output_event_bytes, readWhole, type ChunkSource, type OutputRouter } from './stream.ts';

const OK = CORE_ENUM.Status.OK;
const S = CORE_ENUM.Status;

/** As sxml xpath: entity expansion is bounded, nesting is not. */
const maximum_expansion_byte_count = 4 * 1024 * 1024;

/** The URI the uca-collation feature asks for its DUCET by. */
export const ducet_uri = 'http://www.unicode.org/Public/UCA/16.0.0/allkeys.txt';

const status_names = new Map<number, string>(Object.entries(S).map(([name, value]) => [value as number, name]));

/** The name of an sxml_status, such as 'DYNAMIC_ERROR'. */
export function statusName(status: number): string {
  return status_names.get(status) ?? 'INVALID_ARGUMENT';
}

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
export class CoreValue implements CoreOwned {
  readonly sequence: C.Sequence;
  private readonly core: CoreProcessor;

  constructor(core: CoreProcessor, sequence: C.Sequence) {
    this.core = core;
    this.sequence = sequence;
  }

  release(): void {
    this.core.releaseSequence(this.sequence);
    this.core.core.free(this.sequence.coreAddress);
  }
}

/** A compiled XPath expression and the names of its external variables,
 *  interned, in the order compile was given them. */
export class CoreExpression implements CoreOwned {
  readonly expression: number;
  readonly variableNames: readonly number[];
  private readonly core: CoreProcessor;

  constructor(core: CoreProcessor, expression: number, variableNames: readonly number[]) {
    this.core = core;
    this.expression = expression;
    this.variableNames = variableNames;
  }

  release(): void {
    this.core.core.scoped((arena) =>
      arena.call(C.XpathExpressionDestroyFrame, (frame) => {
        frame.expression = this.expression;
      }),
    );
  }
}

/** One call into core: the memory of its frames and requests, freed when
 *  the call ends, and the error record core fills when it fails. */
export class CoreCall {
  readonly core: CoreProcessor;
  readonly arena: CoreArena;
  readonly record: C.ErrorRecord;

  constructor(core: CoreProcessor) {
    this.core = core;
    this.arena = new CoreArena(core.core);
    this.record = this.arena.struct(C.ErrorRecord);
  }

  /** Throws the failure of a call that returned status, unless OK. */
  check(status: number): void {
    if (status !== OK) {
      throw this.core.failure(status, this.record);
    }
  }

  /** A pointer-sized slot for a function's out parameter: its address. */
  slot(): number {
    return this.arena.allocate(8);
  }

  /** The pointer a function wrote into a slot. */
  read(slot: number): number {
    return new DataView(this.core.core.memory.buffer).getUint32(slot, true);
  }

  close(): void {
    this.arena.close();
  }
}

export class CoreProcessor {
  readonly core: Core;
  /** Memory that lives as long as the processor: its allocator, its
   *  resolver's target and what core keeps a pointer to. */
  readonly memory: CoreArena;
  private readonly configuration: CoreProcessorConfiguration;
  private countingAllocator = 0;
  readonly allocator: C.Allocator;
  private readonly resolverTarget: number;
  processor = 0;
  itemHeap = 0;
  namePool = 0;
  private parameterReader = 0;
  private outputBuffer = 0;

  /** The chunk sources the resolver delivered, by the reader state core
   *  hands back: the target's address. */
  private readonly readers = new Map<number, ChunkReader>();
  /** The answers core borrows until it releases them, by the address of
   *  their content, which is malloc's. */
  private readonly answers = new Set<number>();
  /** Why the resolver had no answer, which core borrows. */
  private readonly noAnswer: C.ByteView;
  /** The resolver of the mounted bundle, asked before the binding's; 0
   *  while none is mounted. */
  private bundleResolver = 0;
  /** bundleResolver as the interface core made of it. */
  private readonly bundleInterface: C.ResourceResolver;
  /** The sxml_bundle mounted now: 0 for none. */
  mountedBundle = 0;

  /** How many callbacks run now, one inside another: while any does, the
   *  processor must not be used (D71). */
  private callbackDepth = 0;
  /** What a callback threw during the current call; rethrown after it. */
  callbackFailure: unknown = undefined;
  private hasCallbackFailure = false;

  constructor(core: Core, configuration: CoreProcessorConfiguration) {
    this.core = core;
    this.configuration = configuration;
    const memory = new CoreArena(core);
    this.memory = memory;
    this.noAnswer = memory.struct(C.ByteView);
    memory.put(this.noAnswer, 'The resolver has no such resource');
    this.bundleInterface = memory.struct(C.ResourceResolver);
    const defaultAllocator = memory.call(C.DefaultAllocatorFrame).returned;
    const countingSlot = memory.allocate(8);
    const made = memory.call(C.CountingAllocatorCreateFrame, (frame) => {
      frame.allocator.copyFrom(defaultAllocator);
      const counting = memory.struct(C.CountingAllocatorConfiguration);
      counting.backingAllocator.copyFrom(defaultAllocator);
      counting.failingAllocationNumber = BigInt(configuration.failingAllocationNumber);
      frame.configuration = counting.coreAddress;
      frame.countingAllocator = countingSlot;
    });
    if (made.returned !== OK) {
      memory.close();
      throw configuration.error(outOfMemoryFailure());
    }
    this.countingAllocator = this.pointer(countingSlot);
    this.allocator = memory.call(C.CountingAllocatorAsAllocatorFrame, (frame) => {
      frame.countingAllocator = this.countingAllocator;
    }).returned;
    this.resolverTarget = memory.target((callback, frame) => this.answer(callback, frame));
    const [features, featureCount] = this.selectedFeatures(configuration.features);
    const slot = memory.allocate(8);
    let status = memory.call(C.ProcessorCreateFrame, (frame) => {
      frame.allocator.copyFrom(this.allocator);
      const processor = memory.struct(C.ProcessorConfiguration);
      processor.allocator.copyFrom(this.allocator);
      processor.limits.xmlLimits.maximumEntityExpansionByteCount = maximum_expansion_byte_count;
      processor.limits.maximumEvaluationStepCount = BigInt(configuration.stepLimit);
      processor.resourceResolver.state = this.resolverTarget;
      processor.resourceResolver.operations = core.operations(CORE_OPERATIONS.RESOURCE_RESOLVER);
      processor.clock.copyFrom(memory.call(C.SystemClockFrame).returned);
      processor.optionalFeatures.optionalFeatures = features;
      processor.optionalFeatures.optionalFeatureCount = featureCount;
      processor.sourceLocationPolicy = configuration.locations;
      if (configuration.codeLanguages !== 0) {
        processor.sourceCodeLanguages.copyFrom(core.at(C.SourceCodeLanguageView, configuration.codeLanguages));
      }
      frame.configuration = processor.coreAddress;
      frame.processor = slot;
    }).returned;
    if (status === OK) {
      this.processor = this.pointer(slot);
      this.itemHeap = memory.call(C.ProcessorGetItemHeapFrame, (frame) => {
        frame.processor = this.processor;
      }).returned;
      this.namePool = memory.call(C.ProcessorGetNamePoolFrame, (frame) => {
        frame.processor = this.processor;
      }).returned;
      status = memory.call(C.SerializationParameterReaderCreateFrame, (frame) => {
        frame.allocator.copyFrom(this.allocator);
        const reader = memory.struct(C.SerializationParameterReaderConfiguration);
        reader.allocator.copyFrom(this.allocator);
        reader.itemHeap = this.itemHeap;
        frame.configuration = reader.coreAddress;
        frame.parameterReader = slot;
      }).returned;
    }
    if (status === OK) {
      this.parameterReader = this.pointer(slot);
      status = memory.call(C.OutputBufferCreateFrame, (frame) => {
        frame.allocator.copyFrom(this.allocator);
        const buffer = memory.struct(C.OutputBufferConfiguration);
        buffer.allocator.copyFrom(this.allocator);
        frame.configuration = buffer.coreAddress;
        frame.outputBuffer = slot;
      }).returned;
    }
    if (status === OK) {
      this.outputBuffer = this.pointer(slot);
    } else {
      this.destroyParts();
      memory.close();
      throw configuration.error(status === S.OUT_OF_MEMORY ? outOfMemoryFailure() : plainFailure(status, ''));
    }
  }

  /** The pointer at address in the module's memory. */
  private pointer(address: number): number {
    return new DataView(this.core.memory.buffer).getUint32(address, true);
  }

  /** The features named, in the order of sxml_all_optional_features, as
   *  an array of sxml_optional_feature in memory and its count. */
  private selectedFeatures(names: readonly string[]): [number, number] {
    const all = this.memory.call(C.AllOptionalFeaturesFrame).returned;
    const count = all.optionalFeatureCount;
    const selected = this.memory.allocate(Math.max(count, 1) * C.OptionalFeature.sizeOf);
    let selectedCount = 0;
    for (let index = 0; index < count; index += 1) {
      const feature = this.core.at(C.OptionalFeature, all.optionalFeatures, index);
      const name = this.core.text(
        this.memory.call(C.OptionalFeatureGetNameFrame, (frame) => frame.feature.copyFrom(feature)).returned,
      );
      if (names.includes(name)) {
        this.core.at(C.OptionalFeature, selected, selectedCount).copyFrom(feature);
        selectedCount += 1;
      }
    }
    return [selected, selectedCount];
  }

  /** The allocations not yet released. */
  get liveAllocationCount(): number {
    return Number(
      this.core.scoped((arena) =>
        arena.call(C.CountingAllocatorReadCountsFrame, (frame) => {
          frame.countingAllocator = this.countingAllocator;
        }).returned.liveAllocationCount,
      ),
    );
  }

  /** Forgets the error last raised, which the error record of a failed
   *  call refers to. */
  clearRaisedError(): void {
    this.core.scoped((arena) =>
      arena.call(C.ItemHeapClearRaisedErrorFrame, (frame) => {
        frame.itemHeap = this.itemHeap;
      }),
    );
  }

  releaseSequence(sequence: C.Sequence): void {
    this.core.scoped((arena) => arena.call(C.SequenceReleaseFrame, (frame) => frame.sequence.copyFrom(sequence)));
  }

  /** Destroys the processor and returns how many allocations it left. */
  destroy(): number {
    this.clearRaisedError();
    const leaked = this.destroyParts();
    this.memory.close();
    return leaked;
  }

  /** Destroys what the constructor made, in reverse; returns the
   *  allocations left. */
  private destroyParts(): number {
    this.core.scoped((arena) => {
      if (this.outputBuffer !== 0) {
        arena.call(C.OutputBufferDestroyFrame, (frame) => {
          frame.outputBuffer = this.outputBuffer;
        });
      }
      if (this.parameterReader !== 0) {
        arena.call(C.SerializationParameterReaderDestroyFrame, (frame) => {
          frame.parameterReader = this.parameterReader;
        });
      }
      if (this.processor !== 0) {
        arena.call(C.ProcessorDestroyFrame, (frame) => {
          frame.processor = this.processor;
        });
      }
    });
    this.mount(0);
    const leaked = this.countingAllocator === 0 ? 0 : this.liveAllocationCount;
    if (this.countingAllocator !== 0) {
      this.core.scoped((arena) =>
        arena.call(C.CountingAllocatorDestroyFrame, (frame) => {
          frame.countingAllocator = this.countingAllocator;
        }),
      );
    }
    for (const reader of this.readers.values()) {
      try {
        reader.close();
      } catch {
        // Nothing reads it any more.
      }
    }
    this.readers.clear();
    for (const address of this.answers) {
      this.core.free(address);
    }
    this.answers.clear();
    return leaked;
  }

  /** Whether a callback runs now. */
  get isInCallback(): boolean {
    return this.callbackDepth > 0;
  }

  /** Runs body as a callback of a call: the processor refuses to be used,
   *  and what body throws is kept for the call to rethrow. Returns the
   *  status the callback answers core with. */
  callback(body: () => void): number {
    this.callbackDepth += 1;
    try {
      body();
      return OK;
    } catch (thrown) {
      if (!this.hasCallbackFailure) {
        this.hasCallbackFailure = true;
        this.callbackFailure = thrown;
      }
      return S.INPUT_OUTPUT_FAILED;
    } finally {
      this.callbackDepth -= 1;
    }
  }

  /** Forgets a callback failure kept from an earlier call. */
  forgetCallbackFailure(): void {
    this.hasCallbackFailure = false;
    this.callbackFailure = undefined;
  }

  // ------------------------------------------------------------- Resolver

  /** Answers the resolver's callbacks: resolve and release. */
  private answer(callback: number, address: number): void {
    if (callback === CORE_CALLBACK.RESOURCE_RESOLVER_OPERATIONS_RESOLVE) {
      const frame = this.core.at(C.ResourceResolverOperationsResolveFrame, address);
      frame.returned = this.resolve(
        this.core.at(C.ResourceRequest, frame.request),
        this.core.at(C.Resource, frame.resource),
      );
    } else if (callback === CORE_CALLBACK.RESOURCE_RESOLVER_OPERATIONS_RELEASE) {
      const frame = this.core.at(C.ResourceResolverOperationsReleaseFrame, address);
      const resource = this.core.at(C.Resource, frame.resource);
      const reader = this.readers.get(resource.byteReader.state);
      if (reader !== undefined) {
        this.readers.delete(resource.byteReader.state);
        try {
          reader.close();
        } catch {
          // sxml no longer reads it; a failure to close changes nothing.
        }
      } else if (this.answers.delete(resource.content.bytes)) {
        this.core.free(resource.content.bytes);
      } else if (this.bundleResolver !== 0) {
        // Not an answer of ours: the bundle's.
        this.core.scoped((arena) =>
          arena.through(
            C.ResourceResolverOperationsReleaseFrame,
            CORE_CALLBACK.RESOURCE_RESOLVER_OPERATIONS_RELEASE,
            this.bundleInterface.operations,
            (release) => {
              release.state = this.bundleInterface.state;
              release.resource = frame.resource;
            },
          ),
        );
      }
    }
  }

  /** Mounts bundle, an sxml_bundle, as the resolver asked first, or
   *  unmounts when 0. The caller keeps the bundle open while it is
   *  mounted. */
  mount(bundle: number): void {
    if (this.bundleResolver !== 0) {
      this.core.scoped((arena) =>
        arena.call(C.BundleResolverDestroyFrame, (frame) => {
          frame.resolver = this.bundleResolver;
        }),
      );
      this.bundleResolver = 0;
      this.mountedBundle = 0;
    }
    if (bundle === 0) {
      return;
    }
    this.calling((call) => {
      const slot = call.slot();
      call.check(
        call.arena.call(C.BundleResolverCreateFrame, (frame) => {
          const configuration = call.arena.struct(C.BundleResolverConfiguration);
          configuration.allocator.copyFrom(this.allocator);
          configuration.bundle = bundle;
          frame.configuration = configuration.coreAddress;
          frame.resolver = slot;
        }).returned,
      );
      this.bundleResolver = call.read(slot);
      this.mountedBundle = bundle;
      this.bundleInterface.copyFrom(
        call.arena.call(C.BundleResolverAsResourceResolverFrame, (frame) => {
          frame.resolver = this.bundleResolver;
        }).returned,
      );
    });
  }

  private resolve(request: C.ResourceRequest, resource: C.Resource): number {
    if (this.bundleResolver !== 0) {
      const bundled = this.core.scoped((arena) =>
        arena.through(
          C.ResourceResolverOperationsResolveFrame,
          CORE_CALLBACK.RESOURCE_RESOLVER_OPERATIONS_RESOLVE,
          this.bundleInterface.operations,
          (frame) => {
            frame.state = this.bundleInterface.state;
            frame.request = request.coreAddress;
            frame.resource = resource.coreAddress;
          },
        ).returned,
      );
      if (bundled !== OK || resource.resourceForm !== CORE_ENUM.ResourceForm.NONE) {
        return bundled;
      }
    }
    const kind = request.resourceKind;
    const absoluteUri = this.core.text(request.absoluteUri);
    const asked: CoreResourceRequest = { kind, uriReference: this.core.text(request.uriReference), absoluteUri };
    let answer: CoreAnswer;
    const resolver = this.configuration.resolver;
    if (resolver !== undefined) {
      let delivered = false;
      const status = this.callback(() => {
        answer = resolver(asked);
        if (answer !== null && answer !== undefined && typeof answer !== 'string' && !(answer instanceof Uint8Array)) {
          // A chunk source: read as it is parsed for an XML document,
          // whole for the other kinds.
          if (kind === CORE_ENUM.ResourceKind.XML_DOCUMENT) {
            this.deliverReader(new ChunkReader(answer), resource);
            delivered = true;
          } else {
            answer = readWhole(answer);
          }
        }
      });
      if (status !== OK || delivered) {
        return status;
      }
    }
    if ((answer === null || answer === undefined) && kind === CORE_ENUM.ResourceKind.COLLATION_DATA && absoluteUri === ducet_uri) {
      answer = this.configuration.collationData();
    }
    if (answer === null || answer === undefined) {
      resource.resourceForm = CORE_ENUM.ResourceForm.NONE;
      resource.description.copyFrom(this.noAnswer);
      return OK;
    }
    const bytes = typeof answer === 'string' ? new TextEncoder().encode(answer) : (answer as Uint8Array);
    const address = this.core.exports.malloc(Math.max(bytes.byteLength, 1));
    if (address === 0) {
      return S.OUT_OF_MEMORY;
    }
    this.core.bytes().set(bytes, address);
    resource.resourceForm = CORE_ENUM.ResourceForm.BYTES;
    resource.content.bytes = address;
    resource.content.byteCount = bytes.byteLength;
    this.answers.add(address);
    return OK;
  }

  /** Hands core a byte reader over reader, released with the resource. */
  private deliverReader(reader: ChunkReader, resource: C.Resource): void {
    const target = this.memory.target((callback, address) => {
      if (callback !== CORE_CALLBACK.BYTE_READER_OPERATIONS_READ) {
        return;
      }
      const frame = this.core.at(C.ByteReaderOperationsReadFrame, address);
      const reading = this.core.at(C.ByteReading, frame.reading);
      frame.returned = this.callback(() => {
        const buffer = this.core.bytes().subarray(frame.buffer.bytes, frame.buffer.bytes + frame.buffer.byteCount);
        const [byteCount, isEnd] = reader.read(buffer);
        reading.byteCount = byteCount;
        reading.isEnd = isEnd || byteCount === 0;
      });
    });
    this.readers.set(target, reader);
    resource.resourceForm = CORE_ENUM.ResourceForm.BYTE_READER;
    resource.byteReader.state = target;
    resource.byteReader.operations = this.core.operations(CORE_OPERATIONS.BYTE_READER);
  }

  // --------------------------------------------------------------- Errors

  /** The failure of a call that returned status: what a callback threw,
   *  else the error record holds, as the shim flattened it. Clears the
   *  raised error afterwards, since the error holds copies. */
  failure(status: number, record: C.ErrorRecord | undefined): unknown {
    if (this.hasCallbackFailure) {
      const thrown = this.callbackFailure;
      this.forgetCallbackFailure();
      this.clearRaisedError();
      return thrown;
    }
    const hasCode =
      record !== undefined &&
      this.core.scoped((arena) =>
        arena.call(C.StatusHasErrorRecordFrame, (frame) => {
          frame.status = status;
        }).returned,
      );
    const text = (view: C.ByteView): string => this.core.text(view);
    const description = record === undefined ? '' : text(record.diagnostic.description);
    const location = record?.diagnostic.location;
    const failure: CoreFailure = {
      status: statusName(status),
      codeNamespaceUri: hasCode ? text(record.code.namespaceUri) : '',
      codeLocalName: hasCode ? text(record.code.localName) : '',
      codePrefix: hasCode ? text(record.code.namespacePrefix) : '',
      description: status === S.OUT_OF_MEMORY && description === '' ? 'Out of memory' : description,
      sourceName: location === undefined ? '' : text(location.sourceName),
      lineNumber: location?.lineNumber ?? 0,
      columnNumber: location?.columnNumber ?? 0,
    };
    this.clearRaisedError();
    return this.configuration.error(failure);
  }

  /** The binding's error of a status with a description and no code. */
  error(status: number, description: string): Error {
    return this.configuration.error(plainFailure(status, description));
  }

  /** Runs body as one call: its memory and error record. */
  calling<R>(body: (call: CoreCall) => R): R {
    const call = new CoreCall(this);
    try {
      return body(call);
    } finally {
      call.close();
    }
  }

  // ---------------------------------------------------------------- Names

  /** The namespace URI's identifier in the name pool. */
  internNamespaceUri(call: CoreCall, namespaceUri: string): number {
    const identifier = call.arena.struct(C.NamespaceUriIdentifier);
    call.check(
      call.arena.call(C.NamePoolInternNamespaceUriFrame, (frame) => {
        frame.namePool = this.namePool;
        call.arena.put(frame.namespaceUri, namespaceUri);
        frame.identifier = identifier.coreAddress;
      }).returned,
    );
    return identifier.index;
  }

  /** The expanded name's identifier in the name pool. */
  internName(call: CoreCall, namespaceUri: string, localName: string): number {
    const uri = this.internNamespaceUri(call, namespaceUri);
    const identifier = call.arena.struct(C.NameIdentifier);
    call.check(
      call.arena.call(C.NamePoolInternNameFrame, (frame) => {
        frame.namePool = this.namePool;
        const request = call.arena.struct(C.NameRequest);
        request.namespaceUri.index = uri;
        call.arena.put(request.localName, localName);
        frame.request = request.coreAddress;
        frame.identifier = identifier.coreAddress;
      }).returned,
    );
    return identifier.index;
  }

  /** An NCName or Q{uri}local, interned. */
  internQName(call: CoreCall, name: string): number {
    const [namespaceUri, localName] = splitName(name);
    return this.internName(call, namespaceUri, localName);
  }

  /** The namespace URI ('' for none) and local name of an interned name. */
  nameParts(call: CoreCall, name: number): [string, string] {
    const parts = call.arena.struct(C.NameParts);
    call.check(
      call.arena.call(C.NamePoolGetNamePartsFrame, (frame) => {
        frame.namePool = this.namePool;
        frame.identifier.index = name;
        frame.parts = parts.coreAddress;
      }).returned,
    );
    const localName = this.core.text(parts.localName);
    // SXML_NAMESPACE_NONE is 0.
    if (parts.namespaceUri.index === 0) {
      return ['', localName];
    }
    const namespaceUri = call.arena.struct(C.ByteView);
    call.check(
      call.arena.call(C.NamePoolGetNamespaceUriFrame, (frame) => {
        frame.namePool = this.namePool;
        frame.identifier.index = parts.namespaceUri.index;
        frame.namespaceUri = namespaceUri.coreAddress;
      }).returned,
    );
    return [this.core.text(namespaceUri), localName];
  }

  /** An interned name as an NCName or Q{uri}local. */
  nameText(call: CoreCall, name: number): string {
    const [namespaceUri, localName] = this.nameParts(call, name);
    return namespaceUri === '' ? localName : `Q{${namespaceUri}}${localName}`;
  }

  /** namespaces, prefix to URI, as an array of sxml_namespace_binding in
   *  the call's memory: its address and count. */
  namespaceBindings(call: CoreCall, namespaces: Readonly<Record<string, string>> | undefined): [number, number] {
    const entries = Object.entries(namespaces ?? {});
    const [address, bindings] = call.arena.array(C.NamespaceBinding, entries.length);
    entries.forEach(([prefix, uri], index) => {
      const binding = bindings[index] as C.NamespaceBinding;
      const identifier = call.arena.struct(C.NamespacePrefixIdentifier);
      call.check(
        call.arena.call(C.NamePoolInternNamespacePrefixFrame, (frame) => {
          frame.namePool = this.namePool;
          call.arena.put(frame.namespacePrefix, prefix);
          frame.identifier = identifier.coreAddress;
        }).returned,
      );
      binding.namespacePrefix.index = identifier.index;
      binding.namespaceUri.index = this.internNamespaceUri(call, uri);
    });
    return [address, entries.length];
  }

  /** bindings, name (NCName or Q{uri}local) or interned name to value, as
   *  an array of sxml_variable_binding in the call's memory: its address
   *  and count. A name without a local name is refused. */
  variableBindings(call: CoreCall, bindings: Iterable<[string | number, C.Sequence]>): [number, number] {
    const list = [...bindings].map(([name, value]): [number, C.Sequence] => {
      const identifier = typeof name === 'number' ? name : this.internQName(call, name);
      if (identifier === 0) {
        throw this.failure(S.INVALID_ARGUMENT, undefined);
      }
      return [identifier, value];
    });
    const [address, elements] = call.arena.array(C.VariableBinding, list.length);
    list.forEach(([name, value], index) => {
      const element = elements[index] as C.VariableBinding;
      element.variableName.index = name;
      element.value.copyFrom(value);
    });
    return [address, list.length];
  }

  // --------------------------------------------------------------- Values

  /** A value that owns sequence, copied into memory of its own. */
  value(sequence: C.Sequence): CoreValue {
    const owned = this.core.owned(C.Sequence);
    owned.copyFrom(sequence);
    return new CoreValue(this, owned);
  }

  /** A value of its own of sequence, which core lends for a call. */
  retained(call: CoreCall, sequence: C.Sequence): CoreValue {
    call.arena.call(C.SequenceRetainFrame, (frame) => frame.sequence.copyFrom(sequence));
    return this.value(sequence);
  }

  /** A value of its own of item, which core lends for a call. */
  retainedItem(call: CoreCall, item: C.Item): CoreValue {
    return this.retained(call, call.arena.call(C.SequenceFromItemFrame, (frame) => frame.item.copyFrom(item)).returned);
  }

  /** Whether sequence has no items; a failure to read it is thrown. */
  isEmpty(call: CoreCall, sequence: C.Sequence): boolean {
    const emptiness = call.arena.struct(C.Emptiness);
    call.check(
      call.arena.call(C.SequenceTestEmptinessFrame, (frame) => {
        frame.sequence.copyFrom(sequence);
        frame.errorRecord = call.record.coreAddress;
        frame.emptiness = emptiness.coreAddress;
      }).returned,
    );
    return emptiness.isEmpty;
  }

  /** The value of one item, which it takes over. */
  valueOf(call: CoreCall, item: C.Item): CoreValue {
    return this.value(call.arena.call(C.SequenceFromItemFrame, (frame) => frame.item.copyFrom(item)).returned);
  }

  /** Parses an XML document (include/sxml/xml.h) into its document node. */
  parse(xml: string | Uint8Array, uri: string): CoreValue {
    return this.calling((call) => {
      const document = call.arena.struct(C.Item);
      call.check(
        call.arena.call(C.ProcessorParseDocumentFrame, (frame) => {
          frame.processor = this.processor;
          const request = call.arena.struct(C.XmlParseRequest);
          call.arena.put(request.input, xml);
          call.arena.put(request.sourceName, uri);
          call.arena.put(request.documentUri, uri);
          call.arena.put(request.baseUri, uri);
          request.diagnostic = call.record.diagnostic.coreAddress;
          frame.request = request.coreAddress;
          frame.documentNode = document.coreAddress;
        }).returned,
      );
      return this.valueOf(call, document);
    });
  }

  /** An xs:string. Refuses a character that is not an XML 1.1 character
   *  (production [2] Char, as fn:codepoints-to-string reads it in F&O
   *  4.0): U+0000, U+FFFE or U+FFFF. */
  string(text: string): CoreValue {
    return this.calling((call) => {
      if (/[\u0000\uFFFE\uFFFF]/.test(text)) {
        throw this.failure(S.INVALID_ARGUMENT, undefined);
      }
      const string = call.arena.struct(C.String);
      call.check(
        call.arena.call(C.StringFromUtf8Frame, (frame) => {
          call.arena.put(frame.utf8, text);
          frame.string = string.coreAddress;
        }).returned,
      );
      const item = call.arena.struct(C.Item);
      call.check(
        call.arena.call(C.AtomicItemMakeFrame, (frame) => {
          frame.itemHeap = this.itemHeap;
          const request = call.arena.struct(C.AtomicItemRequest);
          request.type.copyFrom(this.builtinType(call.arena, CORE_ENUM.BuiltinType.TYPE_XS_STRING));
          request.datum.datumKind = CORE_ENUM.DatumKind.STRING;
          request.datum.datumDetails.string.copyFrom(string);
          frame.request = request.coreAddress;
          frame.item = item.coreAddress;
        }).returned,
      );
      return this.valueOf(call, item);
    });
  }

  builtinType(arena: CoreArena, type: number): C.TypeIdentifier {
    return arena.call(C.BuiltinTypeIdentifierFrame, (frame) => {
      frame.builtinType = type;
    }).returned;
  }

  // ---------------------------------------------------------------- XPath

  /** Compiles an XPath 4.0 expression whose external variables, of type
   *  item()*, are variables (NCNames or Q{uri}local). */
  compile(
    expression: string,
    variables: readonly string[],
    namespaces: Readonly<Record<string, string>> | undefined,
    baseUri: string,
  ): CoreExpression {
    return this.calling((call) => {
      const names = variables.map((name) => this.internQName(call, name));
      const [declarations, declared] = call.arena.array(C.VariableDeclaration, names.length);
      const item = this.builtinType(call.arena, CORE_ENUM.BuiltinType.TYPE_ITEM);
      names.forEach((name, index) => {
        const declaration = declared[index] as C.VariableDeclaration;
        declaration.variableName.index = name;
        declaration.declaredType.itemType.copyFrom(item);
        declaration.declaredType.occurrence = CORE_ENUM.Occurrence.ZERO_OR_MORE;
      });
      const [bindings, bindingCount] = this.namespaceBindings(call, namespaces);
      const slot = call.slot();
      call.check(
        call.arena.call(C.XpathExpressionCreateFrame, (frame) => {
          frame.allocator.copyFrom(this.allocator);
          const configuration = call.arena.struct(C.XpathExpressionConfiguration);
          configuration.processor = this.processor;
          call.arena.put(configuration.expressionText, expression);
          call.arena.put(configuration.sourceName, 'expression');
          configuration.staticContext.namespaceBindings.namespaceBindings = bindings;
          configuration.staticContext.namespaceBindings.namespaceBindingCount = bindingCount;
          call.arena.put(configuration.staticContext.staticBaseUri, baseUri);
          configuration.staticContext.variableDeclarations.variableDeclarations = declarations;
          configuration.staticContext.variableDeclarations.variableDeclarationCount = names.length;
          configuration.errorRecord = call.record.coreAddress;
          frame.configuration = configuration.coreAddress;
          frame.expression = slot;
        }).returned,
      );
      return new CoreExpression(this, call.read(slot), names);
    });
  }

  /** Evaluates expression: context undefined for an absent focus; an
   *  undefined value leaves its variable unbound (XPDY0002). */
  evaluate(expression: CoreExpression, context: C.Sequence | undefined, values: readonly (C.Sequence | undefined)[]): CoreValue {
    return this.calling((call) => {
      const bound: [number, C.Sequence][] = [];
      expression.variableNames.forEach((name, index) => {
        const value = values[index];
        if (value !== undefined) {
          bound.push([name, value]);
        }
      });
      const [bindings, bindingCount] = this.variableBindings(call, bound);
      const result = call.arena.struct(C.Sequence);
      call.check(
        call.arena.call(C.XpathExpressionEvaluateFrame, (frame) => {
          frame.expression = expression.expression;
          const request = call.arena.struct(C.XpathEvaluationRequest);
          if (context !== undefined) {
            request.dynamicContext.hasContextValue = true;
            request.dynamicContext.contextValue.copyFrom(context);
          }
          request.dynamicContext.variableBindings.variableBindings = bindings;
          request.dynamicContext.variableBindings.variableBindingCount = bindingCount;
          request.errorRecord = call.record.coreAddress;
          frame.request = request.coreAddress;
          frame.result = result.coreAddress;
        }).returned,
      );
      return this.value(result);
    });
  }

  // -------------------------------------------------------- Serialization

  /** Serializes value (Serialization 4.0): by the adaptive method without
   *  options, else as fn:serialize does with them (method xml unless they
   *  name another). Returns the bytes, or, with output, writes them there
   *  in chunks and returns none. */
  serialize(value: C.Sequence, options: C.Sequence | undefined, output: ChunkedOutput | undefined): Uint8Array {
    return this.calling((call) => {
      const request = call.arena.struct(C.SerializationRequest);
      request.value.copyFrom(value);
      request.errorRecord = call.record.coreAddress;
      request.serializationParameters.serializationMethod = CORE_ENUM.SerializationMethod.ADAPTIVE;
      if (options !== undefined) {
        call.check(this.readSerializationParameters(call, options, request.serializationParameters));
      }
      return this.writing(call, output, (stream) =>
        call.arena.call(C.SerializeSequenceFrame, (frame) => {
          frame.itemHeap = this.itemHeap;
          frame.request = request.coreAddress;
          frame.outputStream.copyFrom(stream);
        }).returned,
      );
    });
  }

  /** Reads options, a map or an output:serialization-parameters element as
   *  fn:serialize takes them, into parameters; returns the status. */
  readSerializationParameters(call: CoreCall, options: C.Sequence, parameters: C.SerializationParameters): number {
    return call.arena.call(C.SerializationParameterReaderReadFrame, (frame) => {
      frame.parameterReader = this.parameterReader;
      const request = call.arena.struct(C.SerializationParameterReadRequest);
      request.options.copyFrom(options);
      request.errorRecord = call.record.coreAddress;
      frame.request = request.coreAddress;
      frame.parameters = parameters.coreAddress;
    }).returned;
  }

  /** Runs body with an output stream: the processor's output buffer
   *  without output, whose bytes it returns; else a stream that hands
   *  output the bytes, which it flushes at the end. Throws the call's
   *  failure. */
  writing(call: CoreCall, output: ChunkedOutput | undefined, body: (stream: C.OutputStream) => number): Uint8Array {
    if (output === undefined) {
      call.arena.call(C.OutputBufferClearFrame, (frame) => {
        frame.outputBuffer = this.outputBuffer;
      });
      const stream = call.arena.call(C.OutputBufferAsOutputStreamFrame, (frame) => {
        frame.outputBuffer = this.outputBuffer;
      }).returned;
      call.check(body(stream));
      return this.core.copy(
        call.arena.call(C.OutputBufferGetBytesFrame, (frame) => {
          frame.outputBuffer = this.outputBuffer;
        }).returned,
      );
    }
    let status = body(this.stream(call.arena, (bytes) => output.write(bytes)));
    if (status === OK) {
      status = this.callback(() => output.flush());
    }
    call.check(status);
    return new Uint8Array(0);
  }

  /** An output stream whose writes go to write, as callbacks of the call;
   *  its target lives as long as arena. */
  stream(arena: CoreArena, write: (bytes: Uint8Array) => void): C.OutputStream {
    const target = arena.target((_, address) => {
      const frame = this.core.at(C.OutputStreamOperationsWriteFrame, address);
      frame.returned = this.callback(() => write(this.core.copy(frame.bytes)));
    });
    const stream = arena.struct(C.OutputStream);
    stream.state = target;
    stream.operations = this.core.operations(CORE_OPERATIONS.OUTPUT_STREAM);
    return stream;
  }

  /** A trace sink that adds each trace event to results as a message:
   *  xsl:message and failed xsl:assert written by the text method, as sxml
   *  transform writes them (XSLT 4.0, 23.1), fn:trace and fn:message by
   *  the adaptive method, the label in code. A message that cannot be
   *  written is kept as far as it goes; the call goes on. */
  traceSink(call: CoreCall, results: CoreMessage[]): C.TraceSink {
    const target = call.arena.target((_, address) => {
      const frame = this.core.at(C.TraceSinkOperationsReceiveFrame, address);
      const event = this.core.at(C.TraceEvent, frame.event);
      const isXsltMessage = event.traceEventKind === CORE_ENUM.TraceEventKind.XSLT_MESSAGE;
      frame.returned = this.callback(() => {
        const chunks: Uint8Array[] = [];
        this.core.scoped((arena) => {
          const request = arena.struct(C.SerializationRequest);
          request.value.copyFrom(event.value);
          request.serializationParameters.serializationMethod = isXsltMessage
            ? CORE_ENUM.SerializationMethod.TEXT
            : CORE_ENUM.SerializationMethod.ADAPTIVE;
          request.errorRecord = arena.struct(C.ErrorRecord).coreAddress;
          const stream = this.stream(arena, (bytes) => chunks.push(bytes));
          arena.call(C.SerializeSequenceFrame, (serialize) => {
            serialize.itemHeap = this.itemHeap;
            serialize.request = request.coreAddress;
            serialize.outputStream.copyFrom(stream);
          });
        });
        results.push({
          text: new TextDecoder().decode(concatenate(chunks)),
          code: this.core.text(isXsltMessage ? event.errorCode.localName : event.label),
          isTerminating: event.isTerminating,
          sourceName: this.core.text(event.location.sourceName),
          lineNumber: event.location.lineNumber,
          columnNumber: event.location.columnNumber,
        });
      });
    });
    const sink = call.arena.struct(C.TraceSink);
    sink.state = target;
    sink.operations = this.core.operations(CORE_OPERATIONS.TRACE_SINK);
    return sink;
  }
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
export function splitName(name: string): [string, string] {
  const match = /^Q\{([^{}]*)\}(.+)$/.exec(name);
  return match === null ? ['', name] : [match[1] ?? '', match[2] ?? ''];
}

function concatenate(chunks: readonly Uint8Array[]): Uint8Array {
  const whole = new Uint8Array(chunks.reduce((total, chunk) => total + chunk.byteLength, 0));
  let at = 0;
  for (const chunk of chunks) {
    whole.set(chunk, at);
    at += chunk.byteLength;
  }
  return whole;
}

function outOfMemoryFailure(): CoreFailure {
  return plainFailure(S.OUT_OF_MEMORY, 'Out of memory');
}

function plainFailure(status: number, description: string): CoreFailure {
  return {
    status: statusName(status),
    codeNamespaceUri: '',
    codeLocalName: '',
    codePrefix: '',
    description,
    sourceName: '',
    lineNumber: 0,
    columnNumber: 0,
  };
}

/** Gathers a call's output into chunks of capacity bytes for an
 *  OutputRouter: the per-binding output chunking of D343. */
export class ChunkedOutput {
  private readonly router: OutputRouter;
  private readonly chunk: Uint8Array;
  private count = 0;

  constructor(router: OutputRouter, capacity: number) {
    this.router = router;
    this.chunk = new Uint8Array(capacity);
  }

  write(bytes: Uint8Array): void {
    let offset = 0;
    while (offset < bytes.byteLength) {
      const copied = Math.min(bytes.byteLength - offset, this.chunk.byteLength - this.count);
      this.chunk.set(bytes.subarray(offset, offset + copied), this.count);
      this.count += copied;
      offset += copied;
      if (this.count === this.chunk.byteLength) {
        this.flush();
      }
    }
  }

  /** Hands on the bytes gathered, if any. */
  flush(): void {
    if (this.count === 0) {
      return;
    }
    const bytes = this.chunk.slice(0, this.count);
    this.count = 0;
    this.router.event(output_event_bytes, bytes, false, () => '');
  }

  /** A result document opened (with its URI) or closed: the bytes gathered
   *  go first, or are dropped when the document was abandoned. */
  mark(kind: number, uri: string, isAbandoned: boolean): void {
    if (isAbandoned) {
      this.count = 0;
    } else {
      this.flush();
    }
    this.router.event(kind, new Uint8Array(0), isAbandoned, () => uri);
  }
}

export type { CoreStruct, CoreType };
