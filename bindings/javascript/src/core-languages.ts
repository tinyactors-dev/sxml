/*
 * The languages over core (D342, D343): XQuery, XSLT, XSD, Schematron and
 * EXI, written in TypeScript over sxml_call, as the Kotlin binding writes
 * them (XQuery.kt, Stylesheet.kt, Schema.kt, Schematron.kt, Exi.kt). Each
 * function runs one call of a CoreProcessor; what a call delivers besides
 * its result (trace events, updated trees, result documents, reports) is
 * gathered into the lists it is given, also when it fails, and handed to
 * the caller's callbacks after it, never during it (D71).
 */
import * as C from './core-types.ts';
import { CORE_CALLBACK, CORE_ENUM, CORE_OPERATIONS } from './core-types.ts';
import {
  type ChunkedOutput,
  type CoreCall,
  type CoreMessage,
  type CoreOwned,
  type CoreProcessor,
  type CoreValue,
} from './core-processor.ts';
import { output_event_result_document_closed, output_event_result_document_opened } from './stream.ts';

const OK = CORE_ENUM.Status.OK;
const S = CORE_ENUM.Status;

// ---------------------------------------------------------------- XQuery

/** A compiled query and whether its body is an updating expression. */
export class CoreQuery implements CoreOwned {
  readonly query: number;
  readonly isUpdating: boolean;
  private readonly core: CoreProcessor;

  constructor(core: CoreProcessor, query: number) {
    this.core = core;
    this.query = query;
    this.isUpdating = core.core.scoped(
      (arena) => arena.call(C.XqueryQueryIsUpdatingFrame, (frame) => (frame.query = query)).returned,
    );
  }

  release(): void {
    this.core.core.scoped((arena) => arena.call(C.XqueryQueryDestroyFrame, (frame) => (frame.query = this.query)));
  }
}

/** What an updating query changed, or a document fn:put stores. */
export type CoreUpdate =
  | { kind: 'updated-tree'; original: CoreValue; updated: CoreValue }
  | { kind: 'put-document'; uri: string; node: CoreValue; parameters: CoreValue | undefined };

/** Compiles an XQuery 4.0 main module with namespaces added to the
 *  predeclared prefixes and those of the processor's features. */
export function compileQuery(
  core: CoreProcessor,
  query: string,
  namespaces: Readonly<Record<string, string>> | undefined,
  baseUri: string,
): CoreQuery {
  return core.calling((call) => {
    const [bindings, bindingCount] = core.namespaceBindings(call, namespaces);
    const slot = call.slot();
    call.check(
      call.arena.call(C.XqueryQueryCreateFrame, (frame) => {
        frame.allocator.copyFrom(core.allocator);
        const configuration = call.arena.struct(C.XqueryQueryConfiguration);
        configuration.processor = core.processor;
        call.arena.put(configuration.expressionText, query);
        call.arena.put(configuration.sourceName, 'query');
        configuration.staticContext.namespaceBindings.namespaceBindings = bindings;
        configuration.staticContext.namespaceBindings.namespaceBindingCount = bindingCount;
        call.arena.put(configuration.staticContext.staticBaseUri, baseUri);
        configuration.errorRecord = call.record.coreAddress;
        frame.configuration = configuration.coreAddress;
        frame.query = slot;
      }).returned,
    );
    return new CoreQuery(core, call.read(slot));
  });
}

/**
 * Evaluates query; adds to messages each trace event and to updates each
 * tree an updating query changed and, when acceptsPutDocuments, each
 * document fn:put stores (without, fn:put raises FOUP0002), also when it
 * fails.
 */
export function evaluateQuery(
  core: CoreProcessor,
  query: CoreQuery,
  context: C.Sequence | undefined,
  variables: Iterable<[string, C.Sequence]>,
  acceptsPutDocuments: boolean,
  messages: CoreMessage[],
  updates: CoreUpdate[],
): CoreValue {
  return core.calling((call) => {
    const [bindings, bindingCount] = core.variableBindings(call, variables);
    const sink = call.arena.target((callback, address) => {
      if (callback === CORE_CALLBACK.XQUERY_UPDATE_SINK_OPERATIONS_RECEIVE_UPDATED_TREE) {
        const frame = core.core.at(C.XqueryUpdateSinkOperationsReceiveUpdatedTreeFrame, address);
        const tree = core.core.at(C.XqueryUpdatedTree, frame.updatedTree);
        frame.returned = core.callback(() => {
          const original = core.retainedItem(call, tree.originalRoot);
          updates.push({ kind: 'updated-tree', original, updated: core.retainedItem(call, tree.updatedRoot) });
        });
      } else if (callback === CORE_CALLBACK.XQUERY_UPDATE_SINK_OPERATIONS_RECEIVE_PUT_DOCUMENT) {
        const frame = core.core.at(C.XqueryUpdateSinkOperationsReceivePutDocumentFrame, address);
        const document = core.core.at(C.XqueryPutDocument, frame.putDocument);
        frame.returned = core.callback(() => {
          const node = core.retainedItem(call, document.node);
          const parameters = core.isEmpty(call, document.serializationParameters)
            ? undefined
            : core.retained(call, document.serializationParameters);
          updates.push({ kind: 'put-document', uri: core.core.text(document.uri), node, parameters });
        });
      }
    });
    // Without receive_put_document, fn:put fails with FOUP0002 (xquery.h).
    const operations = call.arena.struct(C.XqueryUpdateSinkOperations);
    operations.copyFrom(core.core.at(C.XqueryUpdateSinkOperations, core.core.operations(CORE_OPERATIONS.XQUERY_UPDATE_SINK)));
    if (!acceptsPutDocuments) {
      operations.receivePutDocument = 0;
    }
    const result = call.arena.struct(C.Sequence);
    call.check(
      call.arena.call(C.XqueryQueryEvaluateFrame, (frame) => {
        frame.query = query.query;
        const request = call.arena.struct(C.XqueryEvaluationRequest);
        if (context !== undefined) {
          request.dynamicContext.hasContextValue = true;
          request.dynamicContext.contextValue.copyFrom(context);
        }
        request.dynamicContext.variableBindings.variableBindings = bindings;
        request.dynamicContext.variableBindings.variableBindingCount = bindingCount;
        request.dynamicContext.traceSink.copyFrom(core.traceSink(call, messages));
        request.errorRecord = call.record.coreAddress;
        request.updateSink.state = sink;
        request.updateSink.operations = operations.coreAddress;
        frame.request = request.coreAddress;
        frame.result = result.coreAddress;
      }).returned,
    );
    return core.value(result);
  });
}

/** Serializes value with the parameters of query's output declarations,
 *  as CoreProcessor.serialize does. */
export function serializeQueryOutput(
  core: CoreProcessor,
  query: CoreQuery,
  value: C.Sequence,
  output: ChunkedOutput | undefined,
): Uint8Array {
  return core.calling((call) => {
    const request = call.arena.struct(C.SerializationRequest);
    request.value.copyFrom(value);
    request.serializationParameters.copyFrom(
      call.arena.call(C.XqueryQueryGetSerializationParametersFrame, (frame) => (frame.query = query.query)).returned,
    );
    request.errorRecord = call.record.coreAddress;
    return core.writing(call, output, (stream) =>
      call.arena.call(C.SerializeSequenceFrame, (frame) => {
        frame.itemHeap = core.itemHeap;
        frame.request = request.coreAddress;
        frame.outputStream.copyFrom(stream);
      }).returned,
    );
  });
}

// ------------------------------------------------------------------ XSLT

export class CoreStylesheet implements CoreOwned {
  readonly stylesheet: number;
  private readonly core: CoreProcessor;

  constructor(core: CoreProcessor, stylesheet: number) {
    this.core = core;
    this.stylesheet = stylesheet;
  }

  release(): void {
    this.core.core.scoped((arena) =>
      arena.call(C.XsltStylesheetDestroyFrame, (frame) => (frame.stylesheet = this.stylesheet)),
    );
  }
}

/** Compiles a stylesheet whose principal module is text, with its static
 *  parameters (XSLT 4.0, 9.6); every compile error goes to reports, its
 *  code with its prefix (err:XPST0003). */
export function compileStylesheet(
  core: CoreProcessor,
  text: string | Uint8Array,
  baseUri: string,
  parameters: Iterable<[string, C.Sequence]>,
  reports: CoreSchemaReport[],
): CoreStylesheet {
  return core.calling((call) => {
    const [bindings, bindingCount] = core.variableBindings(call, parameters);
    const slot = call.slot();
    call.check(
      call.arena.call(C.XsltStylesheetCreateFrame, (frame) => {
        frame.allocator.copyFrom(core.allocator);
        const configuration = call.arena.struct(C.XsltStylesheetConfiguration);
        configuration.processor = core.processor;
        call.arena.put(configuration.principalModuleText, text);
        configuration.staticParameters.variableBindings = bindings;
        configuration.staticParameters.variableBindingCount = bindingCount;
        call.arena.put(configuration.staticContext.staticBaseUri, baseUri);
        configuration.principalModuleSource = CORE_ENUM.XsltPrincipalModuleSource.TEXT;
        configuration.reportSink.copyFrom(reportSink(core, call, reports, true));
        configuration.errorRecord = call.record.coreAddress;
        frame.configuration = configuration.coreAddress;
        frame.stylesheet = slot;
      }).returned,
    );
    return new CoreStylesheet(core, call.read(slot));
  });
}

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
export function transform(
  core: CoreProcessor,
  stylesheet: CoreStylesheet,
  inputs: CoreTransformInputs,
  output: ChunkedOutput | undefined,
  messages: CoreMessage[],
  documents: CoreResultDocument[],
): [CoreValue, Uint8Array] {
  return core.calling((call) => {
    const arena = call.arena;
    const [stylesheetParameters, stylesheetParameterCount] = core.variableBindings(call, inputs.stylesheetParameters);
    const [templateParameters, templateParameterCount] = core.variableBindings(call, inputs.templateParameters);
    const [tunnelParameters, tunnelParameterCount] = core.variableBindings(call, inputs.tunnelParameters);
    const [argumentsAddress, argumentElements] = arena.array(C.Sequence, inputs.arguments.length);
    inputs.arguments.forEach((argument, index) => argumentElements[index]?.copyFrom(argument));
    const name = (text: string | undefined): number => (text === undefined ? 0 : core.internQName(call, text));
    const definition = arena.struct(C.XsltOutputDefinition);
    call.check(
      arena.call(C.XsltStylesheetGetOutputDefinitionFrame, (frame) => {
        frame.stylesheet = stylesheet.stylesheet;
        frame.outputDefinition = definition.coreAddress;
      }).returned,
    );
    if (inputs.serializationOptions !== undefined) {
      call.check(core.readSerializationParameters(call, inputs.serializationOptions, definition.serializationParameters));
      definition.hasSerializationMethod = true;
    }
    const slot = call.slot();
    call.check(
      arena.call(C.XsltResultDocumentCollectorCreateFrame, (frame) => {
        frame.allocator.copyFrom(core.allocator);
        const configuration = arena.struct(C.XsltResultDocumentCollectorConfiguration);
        configuration.allocator.copyFrom(core.allocator);
        configuration.resultDelivery = inputs.resultDocumentDelivery;
        frame.configuration = configuration.coreAddress;
        frame.collector = slot;
      }).returned,
    );
    const collector = call.read(slot);
    const result = arena.struct(C.Sequence);
    try {
      const bytes = core.writing(call, output, (stream) => {
        const handler =
          inputs.writesDocuments && output !== undefined
            ? documentWriter(core, call, output, stream)
            : arena.call(C.XsltResultDocumentCollectorAsHandlerFrame, (frame) => (frame.collector = collector)).returned;
        const status = arena.call(C.XsltStylesheetTransformFrame, (frame) => {
          frame.stylesheet = stylesheet.stylesheet;
          const request = arena.struct(C.XsltTransformationRequest);
          if (inputs.context !== undefined) {
            request.dynamicContext.hasContextValue = true;
            request.dynamicContext.contextValue.copyFrom(inputs.context);
          }
          request.dynamicContext.variableBindings.variableBindings = stylesheetParameters;
          request.dynamicContext.variableBindings.variableBindingCount = stylesheetParameterCount;
          request.dynamicContext.traceSink.copyFrom(core.traceSink(call, messages));
          if (inputs.selection !== undefined) {
            request.hasInitialMatchSelection = true;
            request.initialMatchSelection.copyFrom(inputs.selection);
          }
          request.templateParameters.variableBindings = templateParameters;
          request.templateParameters.variableBindingCount = templateParameterCount;
          request.tunnelParameters.variableBindings = tunnelParameters;
          request.tunnelParameters.variableBindingCount = tunnelParameterCount;
          request.functionArguments.sequences = argumentsAddress;
          request.functionArguments.sequenceCount = inputs.arguments.length;
          if (inputs.streamedSourceUri !== undefined) {
            arena.put(request.streamedSourceUri, inputs.streamedSourceUri);
          }
          arena.put(request.baseOutputUri, inputs.baseOutputUri);
          request.outputDefinition = definition.coreAddress;
          request.outputStream.copyFrom(stream);
          request.resultDocumentHandler.copyFrom(handler);
          request.errorRecord = call.record.coreAddress;
          request.initialModeName.index = name(inputs.modeName);
          request.initialTemplateName.index = name(inputs.templateName);
          request.initialFunctionName.index = name(inputs.functionName);
          request.invocationKind = inputs.invocationKind;
          request.resultDelivery = inputs.delivery;
          request.selectsUnnamedMode = inputs.selectsUnnamedMode;
          frame.request = request.coreAddress;
          frame.principalResult = result.coreAddress;
        }).returned;
        // Result documents closed before a failure stay with the
        // collector (xslt.h): the host sees them with the error.
        addResultDocuments(core, call, collector, inputs.resultDocumentDelivery, documents);
        return status;
      });
      return [core.value(result), bytes];
    } finally {
      arena.call(C.XsltResultDocumentCollectorDestroyFrame, (frame) => (frame.collector = collector));
    }
  });
}

/** A result document handler that serializes each result document into
 *  stream between its opened and closed events (D294). */
function documentWriter(
  core: CoreProcessor,
  call: CoreCall,
  output: ChunkedOutput,
  stream: C.OutputStream,
): C.XsltResultDocumentHandler {
  const target = call.arena.target((callback, address) => {
    if (callback === CORE_CALLBACK.XSLT_RESULT_DOCUMENT_HANDLER_OPERATIONS_OPEN) {
      const frame = core.core.at(C.XsltResultDocumentHandlerOperationsOpenFrame, address);
      const request = core.core.at(C.XsltResultDocumentRequest, frame.request);
      const opened = core.core.at(C.XsltResultDocumentTarget, frame.target);
      opened.outputStream.copyFrom(stream);
      opened.resultDelivery = CORE_ENUM.XsltResultDelivery.SERIALIZED;
      frame.returned = core.callback(() =>
        output.mark(output_event_result_document_opened, core.core.text(request.absoluteUri), false),
      );
    } else if (callback === CORE_CALLBACK.XSLT_RESULT_DOCUMENT_HANDLER_OPERATIONS_CLOSE) {
      const frame = core.core.at(C.XsltResultDocumentHandlerOperationsCloseFrame, address);
      const document = core.core.at(C.XsltResultDocument, frame.resultDocument);
      frame.returned = core.callback(() =>
        output.mark(output_event_result_document_closed, core.core.text(document.absoluteUri), document.isAbandoned),
      );
    }
  });
  const handler = call.arena.struct(C.XsltResultDocumentHandler);
  handler.state = target;
  handler.operations = core.core.operations(CORE_OPERATIONS.XSLT_RESULT_DOCUMENT_HANDLER);
  return handler;
}

/** Adds each result document collector holds to documents: its URI, and
 *  its bytes or its value (XSLT 4.0, 26.2). */
function addResultDocuments(
  core: CoreProcessor,
  call: CoreCall,
  collector: number,
  delivery: number,
  documents: CoreResultDocument[],
): void {
  const count = call.arena.call(
    C.XsltResultDocumentCollectorGetResultDocumentCountFrame,
    (frame) => (frame.collector = collector),
  ).returned;
  for (let index = 0; index < count; index += 1) {
    const document = call.arena.struct(C.XsltCollectedResultDocument);
    call.check(
      call.arena.call(C.XsltResultDocumentCollectorGetResultDocumentFrame, (frame) => {
        frame.collector = collector;
        frame.resultDocumentIndex = index;
        frame.resultDocument = document.coreAddress;
      }).returned,
    );
    documents.push({
      uri: core.core.text(document.absoluteUri),
      text: core.core.text(document.serializedBytes),
      value:
        delivery === CORE_ENUM.XsltResultDelivery.SERIALIZED ? undefined : core.retained(call, document.value),
    });
  }
}

// ------------------------------------------------------------------- XSD

/** A report of a schema, stylesheet or Schematron compilation, or of a
 *  validation (schema.h, "report sink"). */
export interface CoreSchemaReport {
  code: string;
  description: string;
  sourceName: string;
  lineNumber: number;
  columnNumber: number;
}

export class CoreSchema implements CoreOwned {
  readonly schema: number;
  private readonly core: CoreProcessor;

  constructor(core: CoreProcessor, schema: number) {
    this.core = core;
    this.schema = schema;
  }

  release(): void {
    this.core.core.scoped((arena) => arena.call(C.SchemaDestroyFrame, (frame) => (frame.schema = this.schema)));
  }
}

/**
 * A report sink that adds each report to reports; the compilation or
 * validation goes on (schema.h, "report sink"). With prefixed, the code is
 * the error code's lexical QName, as stylesheet and Schematron
 * compilations report it; otherwise its local name, the constraint name.
 */
function reportSink(core: CoreProcessor, call: CoreCall, reports: CoreSchemaReport[], prefixed: boolean): C.SchemaReportSink {
  const target = call.arena.target((_, address) => {
    const frame = core.core.at(C.SchemaReportSinkOperationsReceiveFrame, address);
    const report = core.core.at(C.SchemaReport, frame.report);
    frame.returned = core.callback(() =>
      reports.push(schemaReport(core, report.code, report.description, report.location, prefixed)),
    );
  });
  const sink = call.arena.struct(C.SchemaReportSink);
  sink.state = target;
  sink.operations = core.core.operations(CORE_OPERATIONS.SCHEMA_REPORT_SINK);
  return sink;
}

function schemaReport(
  core: CoreProcessor,
  code: C.ErrorCode,
  description: C.ByteView,
  location: C.SourceLocation,
  prefixed: boolean,
): CoreSchemaReport {
  const localName = core.core.text(code.localName);
  const prefix = prefixed ? core.core.text(code.namespacePrefix) : '';
  return {
    code: prefix !== '' && localName !== '' ? `${prefix}:${localName}` : localName,
    description: core.core.text(description),
    sourceName: core.core.text(location.sourceName),
    lineNumber: location.lineNumber,
    columnNumber: location.columnNumber,
  };
}

/** An error that stopped a call before the sink saw any report (a
 *  document that is not a schema document at all, schema.h): a report
 *  too, so the list is never empty for a failure with a code. */
function reportUnseenError(core: CoreProcessor, record: C.ErrorRecord, reports: CoreSchemaReport[]): void {
  if (reports.length === 0 && record.code.localName.byteCount !== 0) {
    reports.push(schemaReport(core, record.code, record.diagnostic.description, record.diagnostic.location, false));
  }
}

/** A schema document: its text, or a URI the resolver delivers it for. */
export interface CoreSchemaDocument {
  text: string | Uint8Array | undefined;
  uri: string;
}

/** Compiles the schema documents (XSD 1.1 Part 1, 4.2, 4.3); every report
 *  goes to reports, and the first is also the failure. */
export function compileSchema(
  core: CoreProcessor,
  documents: readonly CoreSchemaDocument[],
  baseUri: string,
  reports: CoreSchemaReport[],
): CoreSchema {
  return core.calling((call) => {
    const arena = call.arena;
    const [address, elements] = arena.array(C.SchemaDocument, documents.length);
    documents.forEach((document, index) => {
      const element = elements[index] as C.SchemaDocument;
      if (document.text !== undefined) {
        element.documentSource = CORE_ENUM.SchemaDocumentSource.TEXT;
        arena.put(element.documentText, document.text);
      } else {
        element.documentSource = CORE_ENUM.SchemaDocumentSource.RESOLVED;
      }
      arena.put(element.documentUri, document.uri);
    });
    const slot = call.slot();
    const status = arena.call(C.SchemaCreateFrame, (frame) => {
      frame.allocator.copyFrom(core.allocator);
      const configuration = arena.struct(C.SchemaConfiguration);
      configuration.processor = core.processor;
      configuration.schemaDocuments.schemaDocuments = address;
      configuration.schemaDocuments.schemaDocumentCount = documents.length;
      arena.put(configuration.baseUri, baseUri);
      configuration.reportSink.copyFrom(reportSink(core, call, reports, false));
      configuration.errorRecord = call.record.coreAddress;
      frame.configuration = configuration.coreAddress;
      frame.schema = slot;
    }).returned;
    if (status !== OK) {
      reportUnseenError(core, call.record, reports);
    }
    call.check(status);
    return new CoreSchema(core, call.read(slot));
  });
}

/** One validation: a document or element node, or XML text with its
 *  document URI; type a type of the schema to validate the root against. */
export interface CoreValidation {
  node: C.Sequence | undefined;
  text: string | Uint8Array | undefined;
  documentUri: string;
  mode: number;
  type: string | undefined;
}

/** As sxml validate: entity expansion is bounded, nesting is not. */
const validation_expansion_byte_count = 4 * 1024 * 1024;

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
export function validate(
  core: CoreProcessor,
  schema: CoreSchema,
  validation: CoreValidation,
  reports: CoreSchemaReport[],
): [number, CoreValue | undefined] {
  return core.calling((call) => {
    const arena = call.arena;
    let arenaTree = 0;
    let validator = 0;
    let parser = 0;
    let baseUri: C.Sequence | undefined;
    let tree = 0;
    try {
      const start = (keepsLocations: boolean, baseUriText: Uint8Array): void => {
        const governingType = arena.struct(C.TypeIdentifier);
        governingType.copyFrom(core.builtinType(arena, CORE_ENUM.BuiltinType.TYPE_NONE));
        if (validation.type !== undefined) {
          const name = core.internQName(call, validation.type);
          if (
            name !== 0 &&
            !arena.call(C.SchemaFindTypeFrame, (frame) => {
              frame.schema = schema.schema;
              frame.typeName.index = name;
              frame.type = governingType.coreAddress;
            }).returned
          ) {
            throw core.error(S.INVALID_ARGUMENT, 'The schema has no type of that name');
          }
        }
        // As sxml_processor_parse_document's trees: destroyed with the
        // last reference (D39).
        const treeSlot = call.slot();
        call.check(
          arena.call(C.ArenaTreeCreateFrame, (frame) => {
            frame.allocator.copyFrom(core.allocator);
            const configuration = arena.struct(C.ArenaTreeConfiguration);
            configuration.allocator.copyFrom(core.allocator);
            configuration.itemHeap = core.itemHeap;
            configuration.keepsLocations = keepsLocations;
            configuration.duplicateAttributePolicy = CORE_ENUM.DuplicateAttributePolicy.REJECT;
            configuration.isDestroyedWhenUnreferenced = true;
            arena.put(configuration.baseUri, baseUriText);
            frame.configuration = configuration.coreAddress;
            frame.arenaTree = treeSlot;
          }).returned,
        );
        arenaTree = call.read(treeSlot);
        const validatorSlot = call.slot();
        call.check(
          arena.call(C.SchemaValidatorCreateFrame, (frame) => {
            frame.allocator.copyFrom(core.allocator);
            const configuration = arena.struct(C.SchemaValidatorConfiguration);
            configuration.schema = schema.schema;
            configuration.validationMode = validation.mode;
            configuration.governingType.copyFrom(governingType);
            configuration.resultBuilder.copyFrom(
              arena.call(C.ArenaTreeAsTreeBuilderFrame, (builder) => (builder.arenaTree = arenaTree)).returned,
            );
            configuration.reportSink.copyFrom(reportSink(core, call, reports, false));
            configuration.errorRecord = call.record.coreAddress;
            frame.configuration = configuration.coreAddress;
            frame.validator = validatorSlot;
          }).returned,
        );
        validator = call.read(validatorSlot);
      };
      const validatorBuilder = (): C.TreeBuilder =>
        arena.call(C.SchemaValidatorAsTreeBuilderFrame, (frame) => (frame.validator = validator)).returned;
      if (validation.node !== undefined) {
        // A copy goes through the validator, so XSD assesses the infoset,
        // not earlier annotations (schema.h).
        const node = firstNode(core, call, validation.node);
        if (node === undefined) {
          throw core.failure(S.INVALID_ARGUMENT, undefined);
        }
        const kind = arena.struct(C.NodeDescription);
        if (
          arena.call(C.NodeDescribeFrame, (frame) => {
            frame.node.copyFrom(node);
            frame.description = kind.coreAddress;
          }).returned !== OK ||
          (kind.nodeKind !== CORE_ENUM.NodeKind.DOCUMENT && kind.nodeKind !== CORE_ENUM.NodeKind.ELEMENT)
        ) {
          throw core.failure(S.INVALID_ARGUMENT, undefined);
        }
        let baseUriText: Uint8Array = new Uint8Array(0);
        if (kind.nodeKind === CORE_ENUM.NodeKind.ELEMENT) {
          // dm:base-uri of an element to validate, the base URI of its copy.
          const made = arena.struct(C.Sequence);
          call.check(
            arena.call(C.NodeMakeBaseUriFrame, (frame) => {
              frame.itemHeap = core.itemHeap;
              const request = arena.struct(C.NodeValueRequest);
              request.node.copyFrom(node);
              frame.request = request.coreAddress;
              frame.baseUri = made.coreAddress;
            }).returned,
          );
          baseUri = made;
          baseUriText = stringBytes(core, call, made);
        }
        // A validated copy keeps its source locations (D318).
        const location = arena.struct(C.SourceLocation);
        const keepsLocations =
          arena.call(C.NodeGetLocationFrame, (frame) => {
            frame.node.copyFrom(node);
            frame.location = location.coreAddress;
          }).returned === OK && location.lineNumber !== 0;
        start(keepsLocations, baseUriText);
        call.check(
          arena.call(C.TreeBuilderCopyNodeFrame, (frame) => {
            frame.builder.copyFrom(validatorBuilder());
            const request = arena.struct(C.CopyRequest);
            request.node.copyFrom(node);
            request.preservesNamespaces = true;
            request.inheritsNamespaces = true;
            frame.request = request.coreAddress;
          }).returned,
        );
      } else {
        // Parsed into the validator in one pass, as sxml validate does:
        // reports carry the text's locations. External entities are not
        // read (the null entity resolver).
        const parserSlot = call.slot();
        call.check(
          arena.call(C.XmlParserCreateFrame, (frame) => {
            frame.allocator.copyFrom(core.allocator);
            const configuration = arena.struct(C.XmlParserConfiguration);
            configuration.allocator.copyFrom(core.allocator);
            configuration.namePool = core.namePool;
            configuration.limits.maximumEntityExpansionByteCount = validation_expansion_byte_count;
            frame.configuration = configuration.coreAddress;
            frame.parser = parserSlot;
          }).returned,
        );
        parser = call.read(parserSlot);
        start(true, new Uint8Array(0));
        call.check(
          arena.call(C.XmlParserParseFrame, (frame) => {
            frame.parser = parser;
            const request = arena.struct(C.XmlParseRequest);
            arena.put(request.input, validation.text ?? new Uint8Array(0));
            arena.put(request.sourceName, validation.documentUri);
            arena.put(request.documentUri, validation.documentUri);
            arena.put(request.baseUri, validation.documentUri);
            request.diagnostic = call.record.diagnostic.coreAddress;
            frame.request = request.coreAddress;
            frame.builder.copyFrom(validatorBuilder());
          }).returned,
        );
      }
      const outcome = arena.struct(C.ValidationOutcome);
      call.check(
        arena.call(C.SchemaValidatorGetOutcomeFrame, (frame) => {
          frame.validator = validator;
          frame.outcome = outcome.coreAddress;
        }).returned,
      );
      if (outcome.validity === CORE_ENUM.Validity.INVALID) {
        return [outcome.validity, undefined];
      }
      const finished = call.slot();
      call.check(
        arena.call(C.ArenaTreeFinishFrame, (frame) => {
          frame.arenaTree = arenaTree;
          frame.tree = finished;
        }).returned,
      );
      tree = call.read(finished);
      const root = arena.call(C.NodeItemMakeFrame, (frame) => (frame.node.tree = tree)).returned;
      return [outcome.validity, core.valueOf(call, root)];
    } finally {
      if (validator !== 0) {
        arena.call(C.SchemaValidatorDestroyFrame, (frame) => (frame.validator = validator));
      }
      if (tree !== 0) {
        arena.call(C.TreeReleaseFrame, (frame) => (frame.tree = tree));
      } else if (arenaTree !== 0) {
        arena.call(C.ArenaTreeDestroyFrame, (frame) => (frame.arenaTree = arenaTree));
      }
      if (parser !== 0) {
        arena.call(C.XmlParserDestroyFrame, (frame) => (frame.parser = parser));
      }
      if (baseUri !== undefined) {
        core.releaseSequence(baseUri);
      }
    }
  });
}

/** The node of the first item of sequence; undefined when it has none or
 *  it is not a node. */
export function firstNode(core: CoreProcessor, call: CoreCall, sequence: C.Sequence): C.NodeReference | undefined {
  const item = call.arena.struct(C.Item);
  if (
    call.arena.call(C.SequenceGetItemFrame, (frame) => {
      frame.sequence.copyFrom(sequence);
      frame.item = item.coreAddress;
    }).returned !== OK
  ) {
    return undefined;
  }
  const node = call.arena.struct(C.NodeReference);
  return call.arena.call(C.ItemGetNodeFrame, (frame) => {
    frame.item.copyFrom(item);
    frame.node = node.coreAddress;
  }).returned === OK
    ? node
    : undefined;
}

/** The bytes of the string (or xs:anyURI) that is the first item of
 *  sequence; empty when absent. */
function stringBytes(core: CoreProcessor, call: CoreCall, sequence: C.Sequence): Uint8Array {
  const item = call.arena.struct(C.Item);
  const datum = call.arena.struct(C.AtomicDatum);
  if (
    call.arena.call(C.SequenceGetItemFrame, (frame) => {
      frame.sequence.copyFrom(sequence);
      frame.item = item.coreAddress;
    }).returned !== OK ||
    call.arena.call(C.AtomicItemGetDatumFrame, (frame) => {
      frame.item.copyFrom(item);
      frame.datum = datum.coreAddress;
    }).returned !== OK ||
    datum.datumKind !== CORE_ENUM.DatumKind.STRING
  ) {
    return new Uint8Array(0);
  }
  return core.core.copy(datum.datumDetails.string.utf8);
}

// ------------------------------------------------------------ Schematron

export class CoreSchematron implements CoreOwned {
  readonly schematron: number;
  private readonly core: CoreProcessor;

  constructor(core: CoreProcessor, schematron: number) {
    this.core = core;
    this.schematron = schematron;
  }

  release(): void {
    this.core.core.scoped((arena) =>
      arena.call(C.SchematronDestroyFrame, (frame) => (frame.schematron = this.schematron)),
    );
  }

  /** The schema's title, schemaVersion, schematronEdition, queryBinding
   *  and the phase compiled. */
  describe(): {
    title: string;
    schemaVersion: string;
    schematronEdition: string;
    queryBinding: string;
    phase: string;
  } {
    const core = this.core.core;
    return core.scoped((arena) => {
      const description = arena.struct(C.SchematronDescription);
      arena.call(C.SchematronDescribeFrame, (frame) => {
        frame.schematron = this.schematron;
        frame.description = description.coreAddress;
      });
      return {
        title: core.text(description.title),
        schemaVersion: core.text(description.schemaVersion),
        schematronEdition: core.text(description.schematronEdition),
        queryBinding: core.text(description.queryBinding),
        phase: core.text(description.phaseId),
      };
    });
  }
}

/** Compiles a Schematron schema from text, or the document the resolver
 *  delivers for uri without text; every compile error goes to reports, its
 *  code with its prefix (schematron:syntax, err:XPST0003). */
export function compileSchematron(
  core: CoreProcessor,
  text: string | Uint8Array | undefined,
  uri: string,
  baseUri: string,
  phase: string,
  parameters: readonly [string, string][],
  reports: CoreSchemaReport[],
): CoreSchematron {
  return core.calling((call) => {
    const arena = call.arena;
    const [address, elements] = arena.array(C.SchematronParameter, parameters.length);
    parameters.forEach(([name, value], index) => {
      const element = elements[index] as C.SchematronParameter;
      arena.put(element.name, name);
      arena.put(element.value, value);
    });
    const slot = call.slot();
    call.check(
      arena.call(C.SchematronCreateFrame, (frame) => {
        frame.allocator.copyFrom(core.allocator);
        const configuration = arena.struct(C.SchematronConfiguration);
        configuration.processor = core.processor;
        if (text !== undefined) {
          configuration.documentSource = CORE_ENUM.SchematronDocumentSource.TEXT;
          arena.put(configuration.documentText, text);
        } else {
          configuration.documentSource = CORE_ENUM.SchematronDocumentSource.RESOLVED;
        }
        arena.put(configuration.documentUri, uri);
        arena.put(configuration.baseUri, baseUri);
        arena.put(configuration.phaseId, phase);
        configuration.parameters.parameters = address;
        configuration.parameters.parameterCount = parameters.length;
        configuration.reportSink.copyFrom(reportSink(core, call, reports, true));
        configuration.errorRecord = call.record.coreAddress;
        frame.configuration = configuration.coreAddress;
        frame.schematron = slot;
      }).returned,
    );
    return new CoreSchematron(core, call.read(slot));
  });
}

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
  diagnostics: { id: string; language: string; text: string }[];
  properties: { id: string; role: string; scheme: string; text: string }[];
}

/** The kinds of finding, in sxml_schematron_report_kind's order. */
const finding_kinds = ['failed-assert', 'successful-report', 'fired-rule'] as const;

/**
 * Validates node, or text parsed with the processor's location policy,
 * and returns every finding, whether the node is valid, the phase and,
 * with svrl, the reports as one SVRL document.
 */
export function validateSchematron(
  core: CoreProcessor,
  schematron: CoreSchematron,
  node: C.Sequence | undefined,
  text: string | Uint8Array | undefined,
  documentUri: string,
  firedRules: boolean,
  svrl: boolean,
): { findings: CoreSchematronFinding[]; valid: boolean; phase: string; svrl?: string } {
  return core.calling((call) => {
    const arena = call.arena;
    const item = arena.struct(C.Item);
    if (node !== undefined) {
      call.check(
        arena.call(C.SequenceGetItemFrame, (frame) => {
          frame.sequence.copyFrom(node);
          frame.item = item.coreAddress;
        }).returned,
      );
    } else {
      call.check(
        arena.call(C.ProcessorParseDocumentFrame, (frame) => {
          frame.processor = core.processor;
          const request = arena.struct(C.XmlParseRequest);
          arena.put(request.input, text ?? new Uint8Array(0));
          arena.put(request.sourceName, documentUri);
          arena.put(request.documentUri, documentUri);
          arena.put(request.baseUri, documentUri);
          request.diagnostic = call.record.diagnostic.coreAddress;
          frame.request = request.coreAddress;
          frame.documentNode = item.coreAddress;
        }).returned,
      );
    }
    try {
      const findings: CoreSchematronFinding[] = [];
      const sink = arena.target((_, address) => {
        const frame = core.core.at(C.SchematronReportSinkOperationsReceiveFrame, address);
        const report = core.core.at(C.SchematronReport, frame.report);
        frame.returned = core.callback(() => findings.push(schematronFinding(core, report)));
      });
      const chunks: Uint8Array[] = [];
      const stream = core.stream(arena, (bytes) => chunks.push(bytes));
      const outcome = arena.struct(C.SchematronOutcome);
      call.check(
        arena.call(C.SchematronValidateNodeFrame, (frame) => {
          frame.schematron = schematron.schematron;
          const request = arena.struct(C.SchematronValidationRequest);
          request.node.copyFrom(item);
          request.reportSink.state = sink;
          request.reportSink.operations = core.core.operations(CORE_OPERATIONS.SCHEMATRON_REPORT_SINK);
          if (svrl) {
            request.svrlOutputStream.copyFrom(stream);
          }
          request.errorRecord = call.record.coreAddress;
          request.reportsFiredRules = firedRules;
          frame.request = request.coreAddress;
          frame.outcome = outcome.coreAddress;
        }).returned,
      );
      const result: { findings: CoreSchematronFinding[]; valid: boolean; phase: string; svrl?: string } = {
        findings,
        valid: outcome.errorFindingCount === 0,
        phase: core.core.text(outcome.phaseId),
      };
      if (svrl) {
        result.svrl = new TextDecoder().decode(concatenate(chunks));
      }
      return result;
    } finally {
      if (node === undefined) {
        arena.call(C.ItemReleaseFrame, (frame) => frame.item.copyFrom(item));
      }
    }
  });
}

function schematronFinding(core: CoreProcessor, report: C.SchematronReport): CoreSchematronFinding {
  const text = (view: C.ByteView): string => core.core.text(view);
  const diagnostics: CoreSchematronFinding['diagnostics'] = [];
  for (let index = 0; index < report.diagnostics.diagnosticCount; index += 1) {
    const diagnostic = core.core.at(C.SchematronDiagnostic, report.diagnostics.diagnostics, index);
    diagnostics.push({ id: text(diagnostic.diagnosticId), language: text(diagnostic.language), text: text(diagnostic.text) });
  }
  const properties: CoreSchematronFinding['properties'] = [];
  for (let index = 0; index < report.properties.propertyCount; index += 1) {
    const property = core.core.at(C.SchematronProperty, report.properties.properties, index);
    properties.push({
      id: text(property.propertyId),
      role: text(property.role),
      scheme: text(property.scheme),
      text: text(property.text),
    });
  }
  return {
    kind: finding_kinds[report.reportKind % 3] ?? 'failed-assert',
    id: text(report.id),
    role: text(report.role),
    flag: text(report.flag),
    severity: text(report.severity),
    message: text(report.message),
    patternId: text(report.patternId),
    test: text(report.testText),
    path: text(report.nodePath),
    sourceName: text(report.nodeLocation.sourceName),
    document: text(report.documentUri),
    schemaSourceName: text(report.schemaLocation.sourceName),
    isError: report.isError,
    lineNumber: report.nodeLocation.lineNumber,
    columnNumber: report.nodeLocation.columnNumber,
    schemaLineNumber: report.schemaLocation.lineNumber,
    schemaColumnNumber: report.schemaLocation.columnNumber,
    diagnostics,
    properties,
  };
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

// ------------------------------------------------------------------- EXI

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

/** options as core's, in the call's memory. */
function exiOptions(call: CoreCall, options: CoreExiOptions): C.ExiOptions {
  const exi = call.arena.struct(C.ExiOptions);
  exi.alignment = options.alignment;
  exi.fidelity.preservesComments = options.preservesComments;
  exi.fidelity.preservesProcessingInstructions = options.preservesProcessingInstructions;
  exi.fidelity.preservesDtd = options.preservesDtd;
  exi.fidelity.preservesPrefixes = options.preservesPrefixes;
  exi.fidelity.preservesLexicalValues = options.preservesLexicalValues;
  exi.isFragment = options.isFragment;
  exi.isStrict = options.isStrict;
  exi.allowsSelfContained = options.allowsSelfContained;
  if (options.blockSize !== undefined) {
    exi.hasBlockSize = true;
    exi.blockSize = options.blockSize;
  }
  if (options.valueMaxLength !== undefined) {
    exi.hasValueMaxLength = true;
    exi.valueMaxLength = options.valueMaxLength;
  }
  if (options.valuePartitionCapacity !== undefined) {
    exi.hasValuePartitionCapacity = true;
    exi.valuePartitionCapacity = options.valuePartitionCapacity;
  }
  exi.schemaIdentifier.schemaIdentifierKind = CORE_ENUM.ExiSchemaIdentifierKind.EXI_SCHEMA_IDENTIFIER_ABSENT;
  return exi;
}

/** One name of selfContainedElements: an NCName in no namespace or an
 *  EQName Q{uri}local. */
function selfContainedName(core: CoreProcessor, call: CoreCall, name: string): number {
  let namespaceUri = '';
  let localName = name;
  if (name.length > 2 && name.startsWith('Q{')) {
    const close = name.indexOf('}', 2);
    if (close < 0) {
      localName = '';
    } else {
      namespaceUri = name.substring(2, close);
      localName = name.substring(close + 1);
    }
  }
  if (localName === '' || localName.includes(':') || localName.includes('{')) {
    throw core.error(S.INVALID_ARGUMENT, 'a self-contained element is named by an NCName or Q{uri}local');
  }
  return core.internName(call, namespaceUri, localName);
}

/** Encodes value, one document or element node, as an EXI stream. */
export function encodeExi(
  core: CoreProcessor,
  value: C.Sequence,
  options: CoreExiOptions,
  encoding: CoreExiEncoding,
): Uint8Array {
  return core.calling((call) => {
    const arena = call.arena;
    // The encoder takes one document or element node (exi.h).
    const count = call.slot();
    call.check(
      arena.call(C.SequenceCountFrame, (frame) => {
        frame.sequence.copyFrom(value);
        frame.errorRecord = call.record.coreAddress;
        frame.itemCount = count;
      }).returned,
    );
    const root = call.read(count) === 1 ? firstNode(core, call, value) : undefined;
    const description = arena.struct(C.NodeDescription);
    if (
      root === undefined ||
      arena.call(C.NodeDescribeFrame, (frame) => {
        frame.node.copyFrom(root);
        frame.description = description.coreAddress;
      }).returned !== OK ||
      (description.nodeKind !== CORE_ENUM.NodeKind.DOCUMENT && description.nodeKind !== CORE_ENUM.NodeKind.ELEMENT)
    ) {
      throw core.error(S.INVALID_ARGUMENT, 'EXI encodes one document or element node');
    }
    const [names, elements] = arena.array(C.NameIdentifier, encoding.selfContainedElements.length);
    encoding.selfContainedElements.forEach((name, index) => {
      (elements[index] as C.NameIdentifier).index = selfContainedName(core, call, name);
    });
    const slot = call.slot();
    call.check(
      arena.call(C.ExiEncoderCreateFrame, (frame) => {
        frame.allocator.copyFrom(core.allocator);
        const configuration = arena.struct(C.ExiEncoderConfiguration);
        configuration.allocator.copyFrom(core.allocator);
        frame.configuration = configuration.coreAddress;
        frame.encoder = slot;
      }).returned,
    );
    const encoder = call.read(slot);
    try {
      return core.writing(call, undefined, (stream) =>
        arena.call(C.ExiEncoderEncodeFrame, (frame) => {
          frame.encoder = encoder;
          const request = arena.struct(C.ExiEncodeRequest);
          request.root.copyFrom(root);
          request.options = exiOptions(call, options).coreAddress;
          request.schema = options.schema;
          request.headerOptions.includesCookie = encoding.includesCookie;
          request.headerOptions.includesOptions = encoding.includesOptions;
          request.headerOptions.includesSchemaIdentifier = encoding.includesSchemaIdentifier;
          request.canonicalization.isCanonical = encoding.isCanonical;
          request.canonicalization.omitsOptionsDocument = encoding.omitsOptionsDocument;
          request.canonicalization.usesUtcTime = encoding.usesUtcTime;
          request.selfContainedElements.elementNames = names;
          request.selfContainedElements.elementNameCount = encoding.selfContainedElements.length;
          request.diagnostic = call.record.diagnostic.coreAddress;
          frame.request = request.coreAddress;
          frame.outputStream.copyFrom(stream);
        }).returned,
      );
    } finally {
      arena.call(C.ExiEncoderDestroyFrame, (frame) => (frame.encoder = encoder));
    }
  });
}

/** Decodes an EXI stream into a new document; returns its document node. */
export function parseExi(core: CoreProcessor, data: Uint8Array, uri: string, options: CoreExiOptions): CoreValue {
  return core.calling((call) => {
    const arena = call.arena;
    const node = arena.struct(C.Item);
    call.check(
      arena.call(C.ProcessorParseExiDocumentFrame, (frame) => {
        frame.processor = core.processor;
        const request = arena.struct(C.ExiDecodeRequest);
        arena.put(request.input, data);
        request.options = exiOptions(call, options).coreAddress;
        request.schema = options.schema;
        arena.put(request.documentUri, uri);
        arena.put(request.baseUri, uri);
        request.diagnostic = call.record.diagnostic.coreAddress;
        frame.request = request.coreAddress;
        frame.documentNode = node.coreAddress;
      }).returned,
    );
    return core.valueOf(call, node);
  });
}
