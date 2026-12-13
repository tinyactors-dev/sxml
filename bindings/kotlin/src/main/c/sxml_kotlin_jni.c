/*
 * The JNI glue (docs/GLOSSARY.md, "jni_glue"; D238): the only C of the
 * Kotlin binding. Each entry point turns one native request (the Kotlin
 * objects of src/main/kotlin/dev/tinyactors/sxml/Native.kt) into one host
 * shim call (bindings/host/sxml_host.h) and writes what the call made back
 * into the same object: the handle, the error, the output. Nothing else is
 * here: values, side results and errors are the host shim's, so a fix
 * there fixes the JavaScript, Kotlin and Swift bindings at once.
 *
 * Golden files: bindings/host/sxml_host.c for the C, and
 * bindings/javascript/src/index.ts for what a binding does around it.
 *
 * JNI rules (D238):
 * - every entry point is (JNIEnv *, jclass, jobject request): three
 *   parameters;
 * - the field and method IDs are looked up when a processor is made and
 *   kept in its glue state (sxml_kotlin_processor), not in globals; an
 *   entry point finds that state through the request's processor field;
 * - text crosses as byte arrays of UTF-8 (never jstring: JNI's modified
 *   UTF-8 encodes U+0000 and supplementary characters differently), copied
 *   into memory from the processor's allocator (sxml_host_allocate), so
 *   the processor's allocation counts see it (D23);
 * - the resolver is the Kotlin method ProcessorState.resolve, which keeps
 *   what the host's resolver throws and returns a failure status, so the
 *   glue never handles an exception. When the JVM itself leaves one
 *   pending (a byte array it cannot allocate), the glue makes no further
 *   JNI call but those the JNI specification allows then, releases what
 *   it made in C, and returns: the exception reaches Kotlin.
 *
 * Threads: the binding holds the processor's lock around every entry point
 * (D35), so one thread at a time uses a glue state; the environment of the
 * call in progress is kept in it for the resolver, which runs on the same
 * thread inside the call.
 *
 * Only the JNI entry points are exported (sxml_kotlin.map): their names
 * are what JNI looks up, so they are not named sxml_*.
 */
#include "sxml_host.h"

#include "sxml/memory.h"
#include "sxml/status.h"
#include "sxml/view.h"
#include "sxml/xslt.h"

#include <jni.h>

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* What a release request releases (Kotlin HandleKind). */
typedef enum sxml_kotlin_handle_kind {
    SXML_KOTLIN_HANDLE_KIND_VALUE = 0,
    SXML_KOTLIN_HANDLE_KIND_EXPRESSION = 1,
    SXML_KOTLIN_HANDLE_KIND_QUERY = 2,
    SXML_KOTLIN_HANDLE_KIND_STYLESHEET = 3,
    SXML_KOTLIN_HANDLE_KIND_SCHEMA = 4,
    SXML_KOTLIN_HANDLE_KIND_SCHEMATRON = 5,
} sxml_kotlin_handle_kind;

/* Bit positions of ExiRequest.flags (must match Exi.kt). */
typedef enum sxml_kotlin_exi_flag {
    SXML_KOTLIN_EXI_PRESERVE_COMMENTS = 1 << 0,
    SXML_KOTLIN_EXI_PRESERVE_PI = 1 << 1,
    SXML_KOTLIN_EXI_PRESERVE_DTD = 1 << 2,
    SXML_KOTLIN_EXI_PRESERVE_PREFIXES = 1 << 3,
    SXML_KOTLIN_EXI_PRESERVE_LEXICAL_VALUES = 1 << 4,
    SXML_KOTLIN_EXI_IS_FRAGMENT = 1 << 5,
    SXML_KOTLIN_EXI_IS_STRICT = 1 << 6,
    SXML_KOTLIN_EXI_ALLOWS_SELF_CONTAINED = 1 << 7,
    SXML_KOTLIN_EXI_HAS_BLOCK_SIZE = 1 << 8,
    SXML_KOTLIN_EXI_HAS_VALUE_MAX_LENGTH = 1 << 9,
    SXML_KOTLIN_EXI_HAS_VALUE_PARTITION_CAPACITY = 1 << 10,
    SXML_KOTLIN_EXI_INCLUDES_COOKIE = 1 << 11,
    SXML_KOTLIN_EXI_INCLUDES_OPTIONS = 1 << 12,
    SXML_KOTLIN_EXI_IS_CANONICAL = 1 << 13,
    SXML_KOTLIN_EXI_INCLUDES_SCHEMA_ID = 1 << 14,
    SXML_KOTLIN_EXI_OMITS_OPTIONS_DOCUMENT = 1 << 15,
    SXML_KOTLIN_EXI_USES_UTC_TIME = 1 << 16,
} sxml_kotlin_exi_flag;

/* Bit positions of SchematronValidateRequest.flags (must match Schematron.kt). */
typedef enum sxml_kotlin_schematron_flag {
    SXML_KOTLIN_SCHEMATRON_FIRED_RULES = 1 << 0,
    SXML_KOTLIN_SCHEMATRON_SVRL = 1 << 1,
} sxml_kotlin_schematron_flag;

/* ------------------------------------------------------------ Field table */

/* NativeRequest: what every request has. */
typedef struct sxml_kotlin_request_fields {
    jfieldID processor;
    jfieldID handle;
    jfieldID error;
} sxml_kotlin_request_fields;

/* NativeError: sxml_host_error. */
typedef struct sxml_kotlin_error_fields {
    jfieldID status;
    jfieldID code_namespace_uri;
    jfieldID code_local_name;
    jfieldID code_namespace_prefix;
    jfieldID description;
    jfieldID source_name;
    jfieldID line_number;
    jfieldID column_number;
} sxml_kotlin_error_fields;

/* ProcessorRequest. */
typedef struct sxml_kotlin_processor_fields {
    jfieldID failing_allocation_number;
    jfieldID feature_mask;
    jfieldID locations;
    jfieldID step_limit;
    jfieldID state;
    jfieldID allocation_count;
} sxml_kotlin_processor_fields;

/* TextRequest. */
typedef struct sxml_kotlin_text_fields {
    jfieldID text;
    jfieldID uri;
} sxml_kotlin_text_fields;

/* CompileRequest (XPath and XQuery). */
typedef struct sxml_kotlin_compile_fields {
    jfieldID expression_text;
    jfieldID base_uri;
    jfieldID namespaces;
    jfieldID variables;
    jfieldID is_updating;
} sxml_kotlin_compile_fields;

/* EvaluateRequest. */
typedef struct sxml_kotlin_evaluate_fields {
    jfieldID expression;
    jfieldID context;
    jfieldID variable_values;
} sxml_kotlin_evaluate_fields;

/* SerializeRequest. */
typedef struct sxml_kotlin_serialize_fields {
    jfieldID value;
    jfieldID options;
    jfieldID output;
} sxml_kotlin_serialize_fields;

/* ReleaseRequest. */
typedef struct sxml_kotlin_release_fields {
    jfieldID kind;
    jfieldID target;
} sxml_kotlin_release_fields;

/* SideResultRequest's sideResults, and NativeSideResults: the side results
   of a call, flat (sxml_host_side_result_list). */
typedef struct sxml_kotlin_side_result_fields {
    jfieldID side_results;
    jfieldID kinds;
    jfieldID texts;
    jfieldID values;
    jfieldID numbers;
} sxml_kotlin_side_result_fields;

/* NativeBindings: names (namespace URI and local name, in pairs) and one
   value handle per name (sxml_host_binding_list). */
typedef struct sxml_kotlin_binding_fields {
    jfieldID names;
    jfieldID values;
} sxml_kotlin_binding_fields;

/* QueryEvaluateRequest. */
typedef struct sxml_kotlin_query_evaluate_fields {
    jfieldID query;
    jfieldID context;
    jfieldID variables;
    jfieldID accepts_put_documents;
} sxml_kotlin_query_evaluate_fields;

/* BundleRunRequest. */
typedef struct sxml_kotlin_bundle_run_fields {
    jfieldID bundle;
    jfieldID entry_uri;
    jfieldID context;
    jfieldID variables;
} sxml_kotlin_bundle_run_fields;

/* QuerySerializeRequest (value and output are SerializeRequest's). */
typedef struct sxml_kotlin_query_serialize_fields {
    jfieldID query;
} sxml_kotlin_query_serialize_fields;

/* StylesheetCompileRequest. */
typedef struct sxml_kotlin_stylesheet_compile_fields {
    jfieldID stylesheet_text;
    jfieldID base_uri;
    jfieldID static_parameters;
} sxml_kotlin_stylesheet_compile_fields;

/* TransformRequest. */
typedef struct sxml_kotlin_transform_fields {
    jfieldID stylesheet;
    jfieldID global_context_item;
    jfieldID initial_match_selection;
    jfieldID stylesheet_parameters;
    jfieldID template_parameters;
    jfieldID tunnel_parameters;
    jfieldID function_arguments;
    jfieldID base_output_uri;
    jfieldID serialization_options;
    jfieldID names;
    jfieldID invocation_kind;
    jfieldID result_delivery;
    jfieldID result_document_delivery;
    jfieldID selects_unnamed_mode;
    jfieldID streamed_source_uri;
    jfieldID output;
} sxml_kotlin_transform_fields;

/* OutputRequest. */
typedef struct sxml_kotlin_output_fields {
    jfieldID chunk_byte_count;
} sxml_kotlin_output_fields;

/* SchemaCompileRequest. */
typedef struct sxml_kotlin_schema_compile_fields {
    jfieldID documents;
    jfieldID base_uri;
} sxml_kotlin_schema_compile_fields;

/* ValidateRequest. */
typedef struct sxml_kotlin_validate_fields {
    jfieldID schema;
    jfieldID node;
    jfieldID text;
    jfieldID document_uri;
    jfieldID validation_mode;
    jfieldID governing_type;
    jfieldID validity;
} sxml_kotlin_validate_fields;

/* ExiRequest. */
typedef struct sxml_kotlin_exi_fields {
    jfieldID node;
    jfieldID data;
    jfieldID uri;
    jfieldID alignment;
    jfieldID flags;
    jfieldID block_size;
    jfieldID value_max_length;
    jfieldID value_partition_capacity;
    jfieldID schema;
    jfieldID self_contained_names;
    jfieldID output;
} sxml_kotlin_exi_fields;

/* SchematronCompileRequest. */
typedef struct sxml_kotlin_schematron_compile_fields {
    jfieldID text;
    jfieldID uri;
    jfieldID base_uri;
    jfieldID phase;
    jfieldID parameters;
    jfieldID title;
    jfieldID schema_version;
    jfieldID schematron_edition;
    jfieldID query_binding;
    jfieldID effective_phase;
} sxml_kotlin_schematron_compile_fields;

/* SchematronValidateRequest. */
typedef struct sxml_kotlin_schematron_validate_fields {
    jfieldID schematron;
    jfieldID node;
    jfieldID text;
    jfieldID document_uri;
    jfieldID flags;
    jfieldID output;
} sxml_kotlin_schematron_validate_fields;

/* ProgramLoadRequest. */
typedef struct sxml_kotlin_program_load_fields {
    jfieldID kind;
    jfieldID image;
    jfieldID is_updating;
    jfieldID variables;
    jfieldID title;
    jfieldID schema_version;
    jfieldID schematron_edition;
    jfieldID query_binding;
    jfieldID effective_phase;
} sxml_kotlin_program_load_fields;

/* ProgramSaveRequest. */
typedef struct sxml_kotlin_program_save_fields {
    jfieldID kind;
    jfieldID target;
    jfieldID sink;
    jfieldID chunk_size;
    jfieldID output;
} sxml_kotlin_program_save_fields;

/* ProgramDisassembleRequest. */
typedef struct sxml_kotlin_program_disassemble_fields {
    jfieldID kind;
    jfieldID target;
    jfieldID format;
    jfieldID omit_source_locations;
    jfieldID omit_constants;
    jfieldID function_index;
    jfieldID sink;
    jfieldID chunk_size;
    jfieldID output;
} sxml_kotlin_program_disassemble_fields;

/* ProgramChunkSink. */
typedef struct sxml_kotlin_program_sink_members {
    jmethodID write;
} sxml_kotlin_program_sink_members;

/* ProcessorState: the resolver, output writer and byte reader bridges. */
typedef struct sxml_kotlin_state_members {
    jmethodID resolve;
    jfieldID resolver_answer;
    jfieldID resolver_reader;
    jmethodID route_output;
    jmethodID read_chunks;
    jfieldID read_answer;
    jfieldID read_is_end;
    jmethodID release_chunks;
} sxml_kotlin_state_members;

/* Every field and method the glue uses, looked up once per processor. */
typedef struct sxml_kotlin_field_table {
    sxml_kotlin_request_fields request;
    sxml_kotlin_error_fields error;
    sxml_kotlin_processor_fields processor;
    sxml_kotlin_text_fields text;
    sxml_kotlin_compile_fields compile;
    sxml_kotlin_evaluate_fields evaluate;
    sxml_kotlin_serialize_fields serialize;
    sxml_kotlin_release_fields release;
    sxml_kotlin_side_result_fields side_results;
    sxml_kotlin_binding_fields bindings;
    sxml_kotlin_query_evaluate_fields query_evaluate;
    sxml_kotlin_bundle_run_fields bundle_run;
    sxml_kotlin_query_serialize_fields query_serialize;
    sxml_kotlin_stylesheet_compile_fields stylesheet_compile;
    sxml_kotlin_transform_fields transform;
    sxml_kotlin_output_fields output;
    sxml_kotlin_schema_compile_fields schema_compile;
    sxml_kotlin_validate_fields validate;
    sxml_kotlin_exi_fields exi;
    sxml_kotlin_schematron_compile_fields schematron_compile;
    sxml_kotlin_schematron_validate_fields schematron_validate;
    sxml_kotlin_program_load_fields program_load;
    sxml_kotlin_program_save_fields program_save;
    sxml_kotlin_program_disassemble_fields program_disassemble;
    sxml_kotlin_program_sink_members program_sink;
    sxml_kotlin_state_members state;
} sxml_kotlin_field_table;

/* One field to look up: its class, name and JNI type signature. */
typedef struct sxml_kotlin_field_name {
    const char *class_name;
    const char *field_name;
    const char *signature;
    jfieldID *field;
} sxml_kotlin_field_name;

/* ------------------------------------------------------------ Glue state */

/* A processor as the glue holds it: the host shim's processor, the Kotlin
   ProcessorState it calls back, and the table. From the default
   allocator, because the resolver's state exists before the processor. */
typedef struct sxml_kotlin_processor {
    sxml_host_processor *processor;
    /* A global reference to the ProcessorState. */
    jobject state;
    /* The environment of the call in progress, for the resolver. */
    JNIEnv *environment;
    sxml_kotlin_field_table table;
} sxml_kotlin_processor;

/* One entry point's call: its environment, glue state and request. */
typedef struct sxml_kotlin_call {
    JNIEnv *environment;
    sxml_kotlin_processor *glue;
    jobject request;
} sxml_kotlin_call;

#define SXML_KOTLIN_CLASS(name) "dev/tinyactors/sxml/" name
#define SXML_KOTLIN_BYTES "[B"
#define SXML_KOTLIN_TEXTS "[[B"
#define SXML_KOTLIN_BINDINGS "L" SXML_KOTLIN_CLASS("NativeBindings;")

/* Looks up every field of table and the resolver method; false with an
   exception pending (NoSuchFieldError, NoClassDefFoundError) when one is
   missing. */
static bool sxml_kotlin_look_up(JNIEnv *environment, sxml_kotlin_field_table *table) {
    const sxml_kotlin_field_name names[] = {
        {SXML_KOTLIN_CLASS("NativeRequest"), "processor", "J", &table->request.processor},
        {SXML_KOTLIN_CLASS("NativeRequest"), "handle", "J", &table->request.handle},
        {SXML_KOTLIN_CLASS("NativeRequest"), "error", "L" SXML_KOTLIN_CLASS("NativeError;"),
         &table->request.error},
        {SXML_KOTLIN_CLASS("NativeError"), "status", "I", &table->error.status},
        {SXML_KOTLIN_CLASS("NativeError"), "codeNamespaceUri", SXML_KOTLIN_BYTES,
         &table->error.code_namespace_uri},
        {SXML_KOTLIN_CLASS("NativeError"), "codeLocalName", SXML_KOTLIN_BYTES,
         &table->error.code_local_name},
        {SXML_KOTLIN_CLASS("NativeError"), "codeNamespacePrefix", SXML_KOTLIN_BYTES,
         &table->error.code_namespace_prefix},
        {SXML_KOTLIN_CLASS("NativeError"), "description", SXML_KOTLIN_BYTES,
         &table->error.description},
        {SXML_KOTLIN_CLASS("NativeError"), "sourceName", SXML_KOTLIN_BYTES,
         &table->error.source_name},
        {SXML_KOTLIN_CLASS("NativeError"), "lineNumber", "I", &table->error.line_number},
        {SXML_KOTLIN_CLASS("NativeError"), "columnNumber", "I", &table->error.column_number},
        {SXML_KOTLIN_CLASS("ProcessorRequest"), "failingAllocationNumber", "I",
         &table->processor.failing_allocation_number},
        {SXML_KOTLIN_CLASS("ProcessorRequest"), "featureMask", "I",
         &table->processor.feature_mask},
        {SXML_KOTLIN_CLASS("ProcessorRequest"), "locations", "I", &table->processor.locations},
        {SXML_KOTLIN_CLASS("ProcessorRequest"), "stepLimit", "J", &table->processor.step_limit},
        {SXML_KOTLIN_CLASS("ProcessorRequest"), "state", "L" SXML_KOTLIN_CLASS("ProcessorState;"),
         &table->processor.state},
        {SXML_KOTLIN_CLASS("ProcessorRequest"), "allocationCount", "I",
         &table->processor.allocation_count},
        {SXML_KOTLIN_CLASS("TextRequest"), "text", SXML_KOTLIN_BYTES, &table->text.text},
        {SXML_KOTLIN_CLASS("TextRequest"), "uri", SXML_KOTLIN_BYTES, &table->text.uri},
        {SXML_KOTLIN_CLASS("CompileRequest"), "expressionText", SXML_KOTLIN_BYTES,
         &table->compile.expression_text},
        {SXML_KOTLIN_CLASS("CompileRequest"), "baseUri", SXML_KOTLIN_BYTES,
         &table->compile.base_uri},
        {SXML_KOTLIN_CLASS("CompileRequest"), "namespaces", "[" SXML_KOTLIN_BYTES,
         &table->compile.namespaces},
        {SXML_KOTLIN_CLASS("CompileRequest"), "variables", "[" SXML_KOTLIN_BYTES,
         &table->compile.variables},
        {SXML_KOTLIN_CLASS("CompileRequest"), "isUpdating", "Z", &table->compile.is_updating},
        {SXML_KOTLIN_CLASS("EvaluateRequest"), "expression", "J", &table->evaluate.expression},
        {SXML_KOTLIN_CLASS("EvaluateRequest"), "context", "J", &table->evaluate.context},
        {SXML_KOTLIN_CLASS("EvaluateRequest"), "variableValues", "[J",
         &table->evaluate.variable_values},
        {SXML_KOTLIN_CLASS("SerializeRequest"), "value", "J", &table->serialize.value},
        {SXML_KOTLIN_CLASS("SerializeRequest"), "options", "J", &table->serialize.options},
        {SXML_KOTLIN_CLASS("SerializeRequest"), "output", SXML_KOTLIN_BYTES,
         &table->serialize.output},
        {SXML_KOTLIN_CLASS("ReleaseRequest"), "kind", "I", &table->release.kind},
        {SXML_KOTLIN_CLASS("ReleaseRequest"), "target", "J", &table->release.target},
        {SXML_KOTLIN_CLASS("SideResultRequest"), "sideResults",
         "L" SXML_KOTLIN_CLASS("NativeSideResults;"), &table->side_results.side_results},
        {SXML_KOTLIN_CLASS("NativeSideResults"), "kinds", "[I", &table->side_results.kinds},
        {SXML_KOTLIN_CLASS("NativeSideResults"), "texts", SXML_KOTLIN_TEXTS,
         &table->side_results.texts},
        {SXML_KOTLIN_CLASS("NativeSideResults"), "values", "[J", &table->side_results.values},
        {SXML_KOTLIN_CLASS("NativeSideResults"), "numbers", "[I", &table->side_results.numbers},
        {SXML_KOTLIN_CLASS("NativeBindings"), "names", SXML_KOTLIN_TEXTS, &table->bindings.names},
        {SXML_KOTLIN_CLASS("NativeBindings"), "values", "[J", &table->bindings.values},
        {SXML_KOTLIN_CLASS("QueryEvaluateRequest"), "query", "J", &table->query_evaluate.query},
        {SXML_KOTLIN_CLASS("QueryEvaluateRequest"), "context", "J",
         &table->query_evaluate.context},
        {SXML_KOTLIN_CLASS("QueryEvaluateRequest"), "variables", SXML_KOTLIN_BINDINGS,
         &table->query_evaluate.variables},
        {SXML_KOTLIN_CLASS("QueryEvaluateRequest"), "acceptsPutDocuments", "Z",
         &table->query_evaluate.accepts_put_documents},
        {SXML_KOTLIN_CLASS("BundleRunRequest"), "bundleHandle", "J", &table->bundle_run.bundle},
        {SXML_KOTLIN_CLASS("BundleRunRequest"), "entryUri", SXML_KOTLIN_BYTES,
         &table->bundle_run.entry_uri},
        {SXML_KOTLIN_CLASS("BundleRunRequest"), "context", "J", &table->bundle_run.context},
        {SXML_KOTLIN_CLASS("BundleRunRequest"), "variables", SXML_KOTLIN_BINDINGS,
         &table->bundle_run.variables},
        {SXML_KOTLIN_CLASS("QuerySerializeRequest"), "query", "J", &table->query_serialize.query},
        {SXML_KOTLIN_CLASS("StylesheetCompileRequest"), "stylesheetText", SXML_KOTLIN_BYTES,
         &table->stylesheet_compile.stylesheet_text},
        {SXML_KOTLIN_CLASS("StylesheetCompileRequest"), "baseUri", SXML_KOTLIN_BYTES,
         &table->stylesheet_compile.base_uri},
        {SXML_KOTLIN_CLASS("StylesheetCompileRequest"), "staticParameters", SXML_KOTLIN_BINDINGS,
         &table->stylesheet_compile.static_parameters},
        {SXML_KOTLIN_CLASS("TransformRequest"), "stylesheet", "J", &table->transform.stylesheet},
        {SXML_KOTLIN_CLASS("TransformRequest"), "globalContextItem", "J",
         &table->transform.global_context_item},
        {SXML_KOTLIN_CLASS("TransformRequest"), "initialMatchSelection", "J",
         &table->transform.initial_match_selection},
        {SXML_KOTLIN_CLASS("TransformRequest"), "stylesheetParameters", SXML_KOTLIN_BINDINGS,
         &table->transform.stylesheet_parameters},
        {SXML_KOTLIN_CLASS("TransformRequest"), "templateParameters", SXML_KOTLIN_BINDINGS,
         &table->transform.template_parameters},
        {SXML_KOTLIN_CLASS("TransformRequest"), "tunnelParameters", SXML_KOTLIN_BINDINGS,
         &table->transform.tunnel_parameters},
        {SXML_KOTLIN_CLASS("TransformRequest"), "functionArguments", "[J",
         &table->transform.function_arguments},
        {SXML_KOTLIN_CLASS("TransformRequest"), "baseOutputUri", SXML_KOTLIN_BYTES,
         &table->transform.base_output_uri},
        {SXML_KOTLIN_CLASS("TransformRequest"), "serializationOptions", "J",
         &table->transform.serialization_options},
        {SXML_KOTLIN_CLASS("TransformRequest"), "names", SXML_KOTLIN_TEXTS,
         &table->transform.names},
        {SXML_KOTLIN_CLASS("TransformRequest"), "invocationKind", "I",
         &table->transform.invocation_kind},
        {SXML_KOTLIN_CLASS("TransformRequest"), "resultDelivery", "I",
         &table->transform.result_delivery},
        {SXML_KOTLIN_CLASS("TransformRequest"), "resultDocumentDelivery", "I",
         &table->transform.result_document_delivery},
        {SXML_KOTLIN_CLASS("TransformRequest"), "selectsUnnamedMode", "Z",
         &table->transform.selects_unnamed_mode},
        {SXML_KOTLIN_CLASS("TransformRequest"), "streamedSourceUri", SXML_KOTLIN_BYTES,
         &table->transform.streamed_source_uri},
        {SXML_KOTLIN_CLASS("TransformRequest"), "output", SXML_KOTLIN_BYTES,
         &table->transform.output},
        {SXML_KOTLIN_CLASS("OutputRequest"), "chunkByteCount", "I",
         &table->output.chunk_byte_count},
        {SXML_KOTLIN_CLASS("SchemaCompileRequest"), "documents", SXML_KOTLIN_TEXTS,
         &table->schema_compile.documents},
        {SXML_KOTLIN_CLASS("SchemaCompileRequest"), "baseUri", SXML_KOTLIN_BYTES,
         &table->schema_compile.base_uri},
        {SXML_KOTLIN_CLASS("ValidateRequest"), "schema", "J", &table->validate.schema},
        {SXML_KOTLIN_CLASS("ValidateRequest"), "node", "J", &table->validate.node},
        {SXML_KOTLIN_CLASS("ValidateRequest"), "text", SXML_KOTLIN_BYTES, &table->validate.text},
        {SXML_KOTLIN_CLASS("ValidateRequest"), "documentUri", SXML_KOTLIN_BYTES,
         &table->validate.document_uri},
        {SXML_KOTLIN_CLASS("ValidateRequest"), "validationMode", "I",
         &table->validate.validation_mode},
        {SXML_KOTLIN_CLASS("ValidateRequest"), "governingType", SXML_KOTLIN_TEXTS,
         &table->validate.governing_type},
        {SXML_KOTLIN_CLASS("ValidateRequest"), "validity", "I", &table->validate.validity},
        {SXML_KOTLIN_CLASS("ExiRequest"), "node", "J", &table->exi.node},
        {SXML_KOTLIN_CLASS("ExiRequest"), "data", SXML_KOTLIN_BYTES, &table->exi.data},
        {SXML_KOTLIN_CLASS("ExiRequest"), "uri", SXML_KOTLIN_BYTES, &table->exi.uri},
        {SXML_KOTLIN_CLASS("ExiRequest"), "alignment", "I", &table->exi.alignment},
        {SXML_KOTLIN_CLASS("ExiRequest"), "flags", "I", &table->exi.flags},
        {SXML_KOTLIN_CLASS("ExiRequest"), "blockSize", "I", &table->exi.block_size},
        {SXML_KOTLIN_CLASS("ExiRequest"), "valueMaxLength", "I", &table->exi.value_max_length},
        {SXML_KOTLIN_CLASS("ExiRequest"), "valuePartitionCapacity", "I",
         &table->exi.value_partition_capacity},
        {SXML_KOTLIN_CLASS("ExiRequest"), "schema", "J", &table->exi.schema},
        {SXML_KOTLIN_CLASS("ExiRequest"), "selfContainedNames", SXML_KOTLIN_TEXTS,
         &table->exi.self_contained_names},
        {SXML_KOTLIN_CLASS("ExiRequest"), "output", SXML_KOTLIN_BYTES, &table->exi.output},
        {SXML_KOTLIN_CLASS("SchematronCompileRequest"), "text", SXML_KOTLIN_BYTES,
         &table->schematron_compile.text},
        {SXML_KOTLIN_CLASS("SchematronCompileRequest"), "uri", SXML_KOTLIN_BYTES,
         &table->schematron_compile.uri},
        {SXML_KOTLIN_CLASS("SchematronCompileRequest"), "baseUri", SXML_KOTLIN_BYTES,
         &table->schematron_compile.base_uri},
        {SXML_KOTLIN_CLASS("SchematronCompileRequest"), "phase", SXML_KOTLIN_BYTES,
         &table->schematron_compile.phase},
        {SXML_KOTLIN_CLASS("SchematronCompileRequest"), "parameters", SXML_KOTLIN_TEXTS,
         &table->schematron_compile.parameters},
        {SXML_KOTLIN_CLASS("SchematronCompileRequest"), "title", SXML_KOTLIN_BYTES,
         &table->schematron_compile.title},
        {SXML_KOTLIN_CLASS("SchematronCompileRequest"), "schemaVersion", SXML_KOTLIN_BYTES,
         &table->schematron_compile.schema_version},
        {SXML_KOTLIN_CLASS("SchematronCompileRequest"), "schematronEdition", SXML_KOTLIN_BYTES,
         &table->schematron_compile.schematron_edition},
        {SXML_KOTLIN_CLASS("SchematronCompileRequest"), "queryBinding", SXML_KOTLIN_BYTES,
         &table->schematron_compile.query_binding},
        {SXML_KOTLIN_CLASS("SchematronCompileRequest"), "effectivePhase", SXML_KOTLIN_BYTES,
         &table->schematron_compile.effective_phase},
        {SXML_KOTLIN_CLASS("SchematronValidateRequest"), "schematron", "J",
         &table->schematron_validate.schematron},
        {SXML_KOTLIN_CLASS("SchematronValidateRequest"), "node", "J",
         &table->schematron_validate.node},
        {SXML_KOTLIN_CLASS("SchematronValidateRequest"), "text", SXML_KOTLIN_BYTES,
         &table->schematron_validate.text},
        {SXML_KOTLIN_CLASS("SchematronValidateRequest"), "documentUri", SXML_KOTLIN_BYTES,
         &table->schematron_validate.document_uri},
        {SXML_KOTLIN_CLASS("SchematronValidateRequest"), "flags", "I",
         &table->schematron_validate.flags},
        {SXML_KOTLIN_CLASS("SchematronValidateRequest"), "output", SXML_KOTLIN_BYTES,
         &table->schematron_validate.output},
        {SXML_KOTLIN_CLASS("ProgramLoadRequest"), "kind", "I", &table->program_load.kind},
        {SXML_KOTLIN_CLASS("ProgramLoadRequest"), "image", SXML_KOTLIN_BYTES,
         &table->program_load.image},
        {SXML_KOTLIN_CLASS("ProgramLoadRequest"), "isUpdating", "Z",
         &table->program_load.is_updating},
        {SXML_KOTLIN_CLASS("ProgramLoadRequest"), "variables", SXML_KOTLIN_TEXTS,
         &table->program_load.variables},
        {SXML_KOTLIN_CLASS("ProgramLoadRequest"), "title", SXML_KOTLIN_BYTES,
         &table->program_load.title},
        {SXML_KOTLIN_CLASS("ProgramLoadRequest"), "schemaVersion", SXML_KOTLIN_BYTES,
         &table->program_load.schema_version},
        {SXML_KOTLIN_CLASS("ProgramLoadRequest"), "schematronEdition", SXML_KOTLIN_BYTES,
         &table->program_load.schematron_edition},
        {SXML_KOTLIN_CLASS("ProgramLoadRequest"), "queryBinding", SXML_KOTLIN_BYTES,
         &table->program_load.query_binding},
        {SXML_KOTLIN_CLASS("ProgramLoadRequest"), "effectivePhase", SXML_KOTLIN_BYTES,
         &table->program_load.effective_phase},
        {SXML_KOTLIN_CLASS("ProgramSaveRequest"), "kind", "I", &table->program_save.kind},
        {SXML_KOTLIN_CLASS("ProgramSaveRequest"), "target", "J", &table->program_save.target},
        {SXML_KOTLIN_CLASS("ProgramSaveRequest"), "sink",
         "L" SXML_KOTLIN_CLASS("ProgramChunkSink;"), &table->program_save.sink},
        {SXML_KOTLIN_CLASS("ProgramSaveRequest"), "chunkSize", "I",
         &table->program_save.chunk_size},
        {SXML_KOTLIN_CLASS("ProgramSaveRequest"), "output", SXML_KOTLIN_BYTES,
         &table->program_save.output},
        {SXML_KOTLIN_CLASS("ProgramDisassembleRequest"), "kind", "I",
         &table->program_disassemble.kind},
        {SXML_KOTLIN_CLASS("ProgramDisassembleRequest"), "target", "J",
         &table->program_disassemble.target},
        {SXML_KOTLIN_CLASS("ProgramDisassembleRequest"), "format", "I",
         &table->program_disassemble.format},
        {SXML_KOTLIN_CLASS("ProgramDisassembleRequest"), "omitSourceLocations", "Z",
         &table->program_disassemble.omit_source_locations},
        {SXML_KOTLIN_CLASS("ProgramDisassembleRequest"), "omitConstants", "Z",
         &table->program_disassemble.omit_constants},
        {SXML_KOTLIN_CLASS("ProgramDisassembleRequest"), "functionIndex", "I",
         &table->program_disassemble.function_index},
        {SXML_KOTLIN_CLASS("ProgramDisassembleRequest"), "sink",
         "L" SXML_KOTLIN_CLASS("ProgramChunkSink;"), &table->program_disassemble.sink},
        {SXML_KOTLIN_CLASS("ProgramDisassembleRequest"), "chunkSize", "I",
         &table->program_disassemble.chunk_size},
        {SXML_KOTLIN_CLASS("ProgramDisassembleRequest"), "output", SXML_KOTLIN_BYTES,
         &table->program_disassemble.output},
        {SXML_KOTLIN_CLASS("ProcessorState"), "resolverAnswer", SXML_KOTLIN_BYTES,
         &table->state.resolver_answer},
        {SXML_KOTLIN_CLASS("ProcessorState"), "resolverReader", "I",
         &table->state.resolver_reader},
        {SXML_KOTLIN_CLASS("ProcessorState"), "readAnswer", SXML_KOTLIN_BYTES,
         &table->state.read_answer},
        {SXML_KOTLIN_CLASS("ProcessorState"), "readIsEnd", "Z", &table->state.read_is_end},
    };
    for (size_t name_index = 0; name_index < sizeof(names) / sizeof(names[0]); name_index += 1) {
        const sxml_kotlin_field_name *name = &names[name_index];
        jclass field_class = (*environment)->FindClass(environment, name->class_name);
        if (field_class == NULL) {
            return false;
        }
        *name->field =
            (*environment)->GetFieldID(environment, field_class, name->field_name, name->signature);
        (*environment)->DeleteLocalRef(environment, field_class);
        if (*name->field == NULL) {
            return false;
        }
    }
    jclass sink_class = (*environment)->FindClass(environment, SXML_KOTLIN_CLASS("ProgramChunkSink"));
    if (sink_class == NULL) {
        return false;
    }
    table->program_sink.write =
        (*environment)->GetMethodID(environment, sink_class, "write", "([B)V");
    (*environment)->DeleteLocalRef(environment, sink_class);
    if (table->program_sink.write == NULL) {
        return false;
    }
    jclass state_class = (*environment)->FindClass(environment, SXML_KOTLIN_CLASS("ProcessorState"));
    if (state_class == NULL) {
        return false;
    }
    table->state.resolve =
        (*environment)->GetMethodID(environment, state_class, "resolve", "(I[B[B)I");
    table->state.route_output =
        table->state.resolve == NULL
            ? NULL
            : (*environment)->GetMethodID(environment, state_class, "routeOutput", "(I[BZ)I");
    table->state.read_chunks =
        table->state.route_output == NULL
            ? NULL
            : (*environment)->GetMethodID(environment, state_class, "readChunks", "(II)I");
    table->state.release_chunks =
        table->state.read_chunks == NULL
            ? NULL
            : (*environment)->GetMethodID(environment, state_class, "releaseChunks", "(I)V");
    (*environment)->DeleteLocalRef(environment, state_class);
    return table->state.release_chunks != NULL;
}

/* The glue state the request names, with environment kept for the
   resolver; NULL with an exception pending when the request has no
   processor field. */
static sxml_kotlin_processor *sxml_kotlin_glue_of(JNIEnv *environment, jobject request) {
    jclass request_class = (*environment)->GetObjectClass(environment, request);
    const jfieldID field = (*environment)->GetFieldID(environment, request_class, "processor", "J");
    (*environment)->DeleteLocalRef(environment, request_class);
    if (field == NULL) {
        return NULL;
    }
    sxml_kotlin_processor *glue =
        (sxml_kotlin_processor *)(intptr_t)(*environment)->GetLongField(environment, request, field);
    if (glue != NULL) {
        glue->environment = environment;
    }
    return glue;
}

/* -------------------------------------------------------------- Helpers */

static jlong sxml_kotlin_handle_of(const void *handle) {
    return (jlong)(intptr_t)handle;
}

/* The handle a long field of an object holds (0: NULL). */
static void *sxml_kotlin_pointer_of(JNIEnv *environment, jobject owner, jfieldID field) {
    return (void *)(intptr_t)(*environment)->GetLongField(environment, owner, field);
}

/* A new byte array holding view; NULL with an exception pending when the
   JVM cannot allocate it. */
static jbyteArray sxml_kotlin_new_bytes(JNIEnv *environment, sxml_byte_view view) {
    const jsize byte_count = (jsize)view.byte_count;
    jbyteArray bytes = (*environment)->NewByteArray(environment, byte_count);
    if (bytes != NULL && byte_count > 0) {
        (*environment)->SetByteArrayRegion(environment, bytes, 0, byte_count,
                                           (const jbyte *)view.bytes);
    }
    return bytes;
}

/* A byte array field of an object. */
typedef struct sxml_kotlin_byte_field {
    jobject owner;
    jfieldID field;
} sxml_kotlin_byte_field;

/* Sets target to a new byte array of view; does nothing with an exception
   pending. */
static void sxml_kotlin_set_bytes(JNIEnv *environment, sxml_kotlin_byte_field target,
                                  sxml_byte_view view) {
    if ((*environment)->ExceptionCheck(environment)) {
        return;
    }
    jbyteArray bytes = sxml_kotlin_new_bytes(environment, view);
    if (bytes != NULL) {
        (*environment)->SetObjectField(environment, target.owner, target.field, bytes);
        (*environment)->DeleteLocalRef(environment, bytes);
    }
}

/* Writes the processor's error into the request's NativeError. */
static void sxml_kotlin_write_error(const sxml_kotlin_call *call) {
    JNIEnv *environment = call->environment;
    if ((*environment)->ExceptionCheck(environment)) {
        return;
    }
    const sxml_kotlin_field_table *table = &call->glue->table;
    const sxml_host_error *error = sxml_host_error_of(call->glue->processor);
    jobject error_object =
        (*environment)->GetObjectField(environment, call->request, table->request.error);
    if (error_object == NULL) {
        return;
    }
    (*environment)->SetIntField(environment, error_object, table->error.status, (jint)error->status);
    (*environment)->SetIntField(environment, error_object, table->error.line_number,
                                (jint)error->line_number);
    (*environment)->SetIntField(environment, error_object, table->error.column_number,
                                (jint)error->column_number);
    const struct {
        jfieldID field;
        sxml_byte_view text;
    } texts[] = {
        {table->error.code_namespace_uri, error->code_namespace_uri},
        {table->error.code_local_name, error->code_local_name},
        {table->error.code_namespace_prefix, error->code_namespace_prefix},
        {table->error.description, error->description},
        {table->error.source_name, error->source_name},
    };
    for (size_t text_index = 0; text_index < sizeof(texts) / sizeof(texts[0]); text_index += 1) {
        sxml_kotlin_set_bytes(environment,
                              (sxml_kotlin_byte_field){.owner = error_object,
                                                       .field = texts[text_index].field},
                              texts[text_index].text);
    }
    (*environment)->DeleteLocalRef(environment, error_object);
}

/* Writes an out-of-memory failure into the request's NativeError. */
static void sxml_kotlin_write_out_of_memory(JNIEnv *environment, jobject request,
                                            const sxml_kotlin_field_table *table) {
    if ((*environment)->ExceptionCheck(environment)) {
        return;
    }
    jobject error_object = (*environment)->GetObjectField(environment, request, table->request.error);
    if (error_object != NULL) {
        (*environment)->SetIntField(environment, error_object, table->error.status,
                                    (jint)SXML_STATUS_OUT_OF_MEMORY);
        (*environment)->DeleteLocalRef(environment, error_object);
    }
}

/* Writes the handle a call made into the request, or its failure when it
   is NULL. Returns false, so that the caller releases the handle, when an
   exception is pending (the request is then not written). */
static bool sxml_kotlin_finish(const sxml_kotlin_call *call, const void *handle) {
    JNIEnv *environment = call->environment;
    if ((*environment)->ExceptionCheck(environment)) {
        return false;
    }
    if (handle == NULL) {
        sxml_kotlin_write_error(call);
        return true;
    }
    (*environment)->SetLongField(environment, call->request, call->glue->table.request.handle,
                                 sxml_kotlin_handle_of(handle));
    return true;
}

/* ----------------------------------------------------------- Side results */

/* Releases the values of side results that do not reach Kotlin. */
static void sxml_kotlin_release_side_values(sxml_host_side_result_list list) {
    for (size_t result_index = 0; result_index < list.side_result_count; result_index += 1) {
        sxml_host_value_release(list.side_results[result_index].first_value);
        sxml_host_value_release(list.side_results[result_index].second_value);
    }
}

/* The flat arrays of NativeSideResults, made for one list. */
typedef struct sxml_kotlin_side_arrays {
    jintArray kinds;
    jobjectArray texts;
    jlongArray values;
    jintArray numbers;
} sxml_kotlin_side_arrays;

/* Makes the arrays for result_count side results; texts NULL with an
   exception pending when the JVM cannot allocate them. */
static sxml_kotlin_side_arrays sxml_kotlin_side_arrays_make(JNIEnv *environment,
                                                            jsize result_count) {
    sxml_kotlin_side_arrays arrays = {
        .kinds = NULL, .texts = NULL, .values = NULL, .numbers = NULL};
    arrays.kinds = (*environment)->NewIntArray(environment, result_count);
    if (arrays.kinds != NULL) {
        arrays.numbers = (*environment)->NewIntArray(environment, 3 * result_count);
    }
    if (arrays.numbers != NULL) {
        arrays.values = (*environment)->NewLongArray(environment, 2 * result_count);
    }
    if (arrays.values != NULL) {
        jclass bytes_class = (*environment)->FindClass(environment, SXML_KOTLIN_BYTES);
        if (bytes_class != NULL) {
            arrays.texts =
                (*environment)->NewObjectArray(environment, 3 * result_count, bytes_class, NULL);
            (*environment)->DeleteLocalRef(environment, bytes_class);
        }
    }
    return arrays;
}

/* Fills arrays with every side result of list; false with an exception
   pending when a text cannot be allocated. */
static bool sxml_kotlin_side_arrays_fill(JNIEnv *environment, const sxml_kotlin_side_arrays *arrays,
                                         sxml_host_side_result_list list) {
    for (size_t result_index = 0; result_index < list.side_result_count; result_index += 1) {
        const sxml_host_side_result *side_result = &list.side_results[result_index];
        const jsize position = (jsize)result_index;
        const jint kind = (jint)side_result->side_result_kind;
        const jint numbers[3] = {(jint)side_result->line_number, (jint)side_result->column_number,
                                 (jint)side_result->is_terminating};
        const jlong values[2] = {sxml_kotlin_handle_of(side_result->first_value),
                                 sxml_kotlin_handle_of(side_result->second_value)};
        (*environment)->SetIntArrayRegion(environment, arrays->kinds, position, 1, &kind);
        (*environment)->SetIntArrayRegion(environment, arrays->numbers, 3 * position, 3, numbers);
        (*environment)->SetLongArrayRegion(environment, arrays->values, 2 * position, 2, values);
        const sxml_byte_view texts[3] = {side_result->uri, side_result->text, side_result->code};
        for (jsize text_index = 0; text_index < 3; text_index += 1) {
            jbyteArray bytes = sxml_kotlin_new_bytes(environment, texts[text_index]);
            if (bytes == NULL) {
                return false;
            }
            (*environment)->SetObjectArrayElement(environment, arrays->texts,
                                                  3 * position + text_index, bytes);
            (*environment)->DeleteLocalRef(environment, bytes);
        }
    }
    return true;
}

/*
 * Writes a call's side results into the request's NativeSideResults; their
 * values are Kotlin's from then on, to adopt (sxml_host.h). Returns false,
 * with every value released in C, when an exception is pending: Kotlin
 * then never reads the request.
 */
static bool sxml_kotlin_write_side_results(const sxml_kotlin_call *call,
                                           sxml_host_side_result_list list) {
    JNIEnv *environment = call->environment;
    if ((*environment)->ExceptionCheck(environment)) {
        sxml_kotlin_release_side_values(list);
        return false;
    }
    if (list.side_result_count == 0) {
        return true;
    }
    const sxml_kotlin_side_result_fields *fields = &call->glue->table.side_results;
    jobject target = (*environment)->GetObjectField(environment, call->request, fields->side_results);
    sxml_kotlin_side_arrays arrays = {.kinds = NULL, .texts = NULL, .values = NULL, .numbers = NULL};
    if (target != NULL) {
        arrays = sxml_kotlin_side_arrays_make(environment, (jsize)list.side_result_count);
    }
    const bool is_written =
        arrays.texts != NULL && sxml_kotlin_side_arrays_fill(environment, &arrays, list);
    if (is_written) {
        (*environment)->SetObjectField(environment, target, fields->kinds, arrays.kinds);
        (*environment)->SetObjectField(environment, target, fields->texts, arrays.texts);
        (*environment)->SetObjectField(environment, target, fields->values, arrays.values);
        (*environment)->SetObjectField(environment, target, fields->numbers, arrays.numbers);
    } else {
        sxml_kotlin_release_side_values(list);
    }
    (*environment)->DeleteLocalRef(environment, arrays.kinds);
    (*environment)->DeleteLocalRef(environment, arrays.texts);
    (*environment)->DeleteLocalRef(environment, arrays.values);
    (*environment)->DeleteLocalRef(environment, arrays.numbers);
    (*environment)->DeleteLocalRef(environment, target);
    return is_written;
}

/* sxml_kotlin_finish, then the side results; false (the caller releases
   the handle) when either met a pending exception. */
static bool sxml_kotlin_finish_with_side_results(const sxml_kotlin_call *call, const void *handle,
                                                 sxml_host_side_result_list list) {
    const bool is_finished = sxml_kotlin_finish(call, handle);
    const bool is_written = sxml_kotlin_write_side_results(call, list);
    return is_finished && is_written;
}

/* ------------------------------------------------------- Request memory */

/*
 * The memory of one call's request: one block from the processor's
 * allocator holding the host shim's request arrays first and the copied
 * texts after, released together when the call returns.
 */
typedef struct sxml_kotlin_block {
    uint8_t *memory;
    size_t byte_count;
    size_t used_byte_count;
} sxml_kotlin_block;

/* byte_count rounded up to the alignment of any request struct. */
static size_t sxml_kotlin_rounded(size_t byte_count) {
    const size_t alignment = alignof(max_align_t);
    return (byte_count + alignment - 1) / alignment * alignment;
}

/* The bytes of one Kotlin byte array, rounded. */
static size_t sxml_kotlin_measure(JNIEnv *environment, jbyteArray bytes) {
    return bytes == NULL ? 0 : sxml_kotlin_rounded((size_t)(*environment)->GetArrayLength(environment, bytes));
}

/* Allocates block->byte_count bytes from the call's processor; false when
   out of memory. */
static bool sxml_kotlin_block_allocate(const sxml_kotlin_call *call, sxml_kotlin_block *block) {
    block->used_byte_count = 0;
    block->memory = sxml_host_allocate(call->glue->processor, block->byte_count);
    return block->memory != NULL;
}

/* The next byte_count bytes of the block (measured before). */
static void *sxml_kotlin_block_take(sxml_kotlin_block *block, size_t byte_count) {
    void *memory = block->memory + block->used_byte_count;
    block->used_byte_count += sxml_kotlin_rounded(byte_count);
    return memory;
}

/* Copies a Kotlin byte array into the block, as a view of the copy. */
static sxml_byte_view sxml_kotlin_block_copy(JNIEnv *environment, sxml_kotlin_block *block,
                                             jbyteArray bytes) {
    if (bytes == NULL) {
        return (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    }
    const jsize byte_count = (*environment)->GetArrayLength(environment, bytes);
    uint8_t *copy = sxml_kotlin_block_take(block, (size_t)byte_count);
    if (byte_count > 0) {
        (*environment)->GetByteArrayRegion(environment, bytes, 0, byte_count, (jbyte *)copy);
    }
    return (sxml_byte_view){.bytes = copy, .byte_count = (size_t)byte_count};
}

/* ---------------------------------------------------------------- Resolver */

/*
 * The host shim's resolver (sxml_host_resolver): asks ProcessorState.resolve
 * on the calling thread and copies its answer (resolverAnswer) into the
 * requesting processor's memory. A status other than SXML_STATUS_OK stops
 * the call; the binding then rethrows what the host's resolver threw.
 */
static uint32_t sxml_kotlin_resolve(void *state, const sxml_host_resource_request *request,
                                    sxml_host_resource *resource) {
    const sxml_kotlin_processor *glue = state;
    JNIEnv *environment = glue->environment;
    if ((*environment)->ExceptionCheck(environment)) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    jbyteArray uri_reference = sxml_kotlin_new_bytes(environment, request->uri_reference);
    jbyteArray absolute_uri =
        uri_reference == NULL ? NULL : sxml_kotlin_new_bytes(environment, request->absolute_uri);
    jint status = (jint)SXML_STATUS_INPUT_OUTPUT_FAILED;
    if (absolute_uri != NULL) {
        status = (*environment)->CallIntMethod(environment, glue->state, glue->table.state.resolve,
                                               (jint)request->resource_kind, uri_reference,
                                               absolute_uri);
    }
    (*environment)->DeleteLocalRef(environment, uri_reference);
    (*environment)->DeleteLocalRef(environment, absolute_uri);
    if ((*environment)->ExceptionCheck(environment)) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    if (status != (jint)SXML_STATUS_OK) {
        return (uint32_t)status;
    }
    /* A chunk source: read through the byte reader as resolverReader. */
    const jint reader_identifier =
        (*environment)->GetIntField(environment, glue->state, glue->table.state.resolver_reader);
    if (reader_identifier != 0) {
        resource->resource_form = SXML_RESOURCE_FORM_BYTE_READER;
        resource->reader_identifier = (uint32_t)reader_identifier;
        return SXML_STATUS_OK;
    }
    jbyteArray answer =
        (*environment)->GetObjectField(environment, glue->state, glue->table.state.resolver_answer);
    if (answer == NULL) {
        return SXML_STATUS_OK;
    }
    (*environment)->SetObjectField(environment, glue->state, glue->table.state.resolver_answer, NULL);
    const jsize byte_count = (*environment)->GetArrayLength(environment, answer);
    uint8_t *bytes = sxml_host_allocate(request->processor, (size_t)byte_count);
    if (bytes == NULL) {
        (*environment)->DeleteLocalRef(environment, answer);
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    if (byte_count > 0) {
        (*environment)->GetByteArrayRegion(environment, answer, 0, byte_count, (jbyte *)bytes);
    }
    (*environment)->DeleteLocalRef(environment, answer);
    resource->resource_form = SXML_RESOURCE_FORM_BYTES;
    resource->content = (sxml_byte_view){.bytes = bytes, .byte_count = (size_t)byte_count};
    return SXML_STATUS_OK;
}

/* ---------------------------------------------------------------- Streams */

/*
 * The host shim's output writer (sxml_host_output_writer), installed by
 * Native.setOutput around a call that writes to sinks: hands each event
 * to ProcessorState.routeOutput, which keeps what a sink throws and
 * returns a failure status, as resolve does.
 */
static uint32_t sxml_kotlin_route_output(void *state, const sxml_host_output_event *event) {
    const sxml_kotlin_processor *glue = state;
    JNIEnv *environment = glue->environment;
    if ((*environment)->ExceptionCheck(environment)) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    jbyteArray bytes = sxml_kotlin_new_bytes(environment, event->bytes);
    if (bytes == NULL) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    const jint status = (*environment)->CallIntMethod(
        environment, glue->state, glue->table.state.route_output, (jint)event->output_event_kind,
        bytes, event->is_abandoned != 0 ? JNI_TRUE : JNI_FALSE);
    (*environment)->DeleteLocalRef(environment, bytes);
    if ((*environment)->ExceptionCheck(environment)) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    return (uint32_t)status;
}

/*
 * The host shim's byte reader (sxml_host_byte_reader), installed when the
 * processor is made: asks ProcessorState.readChunks for at most the lent
 * buffer's bytes of a chunk source, and copies its answer (readAnswer,
 * readIsEnd) into the buffer.
 */
static uint32_t sxml_kotlin_read_chunks(void *state, sxml_host_read_request *request) {
    const sxml_kotlin_processor *glue = state;
    JNIEnv *environment = glue->environment;
    request->byte_count = 0;
    request->is_end = 1;
    if ((*environment)->ExceptionCheck(environment)) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    const jint status = (*environment)->CallIntMethod(
        environment, glue->state, glue->table.state.read_chunks, (jint)request->reader_identifier,
        (jint)request->buffer.byte_count);
    if ((*environment)->ExceptionCheck(environment)) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    if (status != (jint)SXML_STATUS_OK) {
        return (uint32_t)status;
    }
    jbyteArray answer =
        (*environment)->GetObjectField(environment, glue->state, glue->table.state.read_answer);
    (*environment)->SetObjectField(environment, glue->state, glue->table.state.read_answer, NULL);
    const jsize byte_count =
        answer == NULL ? 0 : (*environment)->GetArrayLength(environment, answer);
    if ((size_t)byte_count > request->buffer.byte_count) {
        (*environment)->DeleteLocalRef(environment, answer);
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (byte_count > 0) {
        (*environment)->GetByteArrayRegion(environment, answer, 0, byte_count,
                                           (jbyte *)request->buffer.bytes);
    }
    (*environment)->DeleteLocalRef(environment, answer);
    request->byte_count = (uint32_t)byte_count;
    request->is_end =
        (*environment)->GetBooleanField(environment, glue->state, glue->table.state.read_is_end) ? 1
                                                                                                : 0;
    return SXML_STATUS_OK;
}

/* The byte reader's release: ProcessorState.releaseChunks closes the
   chunk source. */
static void sxml_kotlin_release_chunks(void *state, uint32_t reader_identifier) {
    const sxml_kotlin_processor *glue = state;
    JNIEnv *environment = glue->environment;
    if ((*environment)->ExceptionCheck(environment)) {
        return;
    }
    (*environment)->CallVoidMethod(environment, glue->state, glue->table.state.release_chunks,
                                   (jint)reader_identifier);
}

/* ----------------------------------------------------------- Entry points */

/* The names JNI looks up for the external functions of
   dev.tinyactors.sxml.Native (JNI 21, "Resolving Native Method Names"). */
/* NOLINTBEGIN(readability-identifier-naming): JNI's names, not sxml_*. */
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *machine, void *reserved);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_library(JNIEnv *environment, jclass owner,
                                                               jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_processorCreate(JNIEnv *environment,
                                                                       jclass owner,
                                                                       jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_processorDestroy(JNIEnv *environment,
                                                                        jclass owner,
                                                                        jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_liveAllocationCount(JNIEnv *environment,
                                                                           jclass owner,
                                                                           jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_setOutput(JNIEnv *environment, jclass owner,
                                                                 jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_parse(JNIEnv *environment, jclass owner,
                                                             jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_string(JNIEnv *environment, jclass owner,
                                                              jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_compile(JNIEnv *environment, jclass owner,
                                                               jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_evaluate(JNIEnv *environment, jclass owner,
                                                                jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_serialize(JNIEnv *environment,
                                                                 jclass owner, jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_release(JNIEnv *environment, jclass owner,
                                                               jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_queryCompile(JNIEnv *environment,
                                                                    jclass owner,
                                                                    jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_queryEvaluate(JNIEnv *environment,
                                                                     jclass owner,
                                                                     jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_querySerialize(JNIEnv *environment,
                                                                      jclass owner,
                                                                      jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_stylesheetCompile(JNIEnv *environment,
                                                                         jclass owner,
                                                                         jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_transform(JNIEnv *environment, jclass owner,
                                                                 jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_schemaCompile(JNIEnv *environment,
                                                                     jclass owner,
                                                                     jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_schemaValidate(JNIEnv *environment,
                                                                      jclass owner,
                                                                      jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_exiEncode(JNIEnv *environment, jclass owner,
                                                                 jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_exiParse(JNIEnv *environment, jclass owner,
                                                                jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_schematronCompile(JNIEnv *environment,
                                                                         jclass owner,
                                                                         jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_schematronValidate(JNIEnv *environment,
                                                                          jclass owner,
                                                                          jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_programInspect(JNIEnv *environment,
                                                                      jclass owner,
                                                                      jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_programLoad(JNIEnv *environment,
                                                                   jclass owner, jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_programSave(JNIEnv *environment,
                                                                   jclass owner, jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_programDisassemble(JNIEnv *environment,
                                                                          jclass owner,
                                                                          jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_bundleOpen(JNIEnv *environment,
                                                                  jclass owner, jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_bundleDestroy(JNIEnv *environment,
                                                                     jclass owner, jlong handle);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_bundleReadEntry(JNIEnv *environment,
                                                                       jclass owner,
                                                                       jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_processorMountBundle(JNIEnv *environment,
                                                                            jclass owner,
                                                                            jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_processorRunBundle(JNIEnv *environment,
                                                                          jclass owner,
                                                                          jobject request);
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_bundleWrite(JNIEnv *environment,
                                                                   jclass owner, jobject request);
/* NOLINTEND(readability-identifier-naming) */

/* The JNI version the glue needs; JNI 1.6 is what Android supports. */
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *machine, void *reserved) {
    (void)machine;
    (void)reserved;
    return JNI_VERSION_1_6;
}

/* LibraryRequest: the version and the feature names (sxml_host_features). */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_library(JNIEnv *environment, jclass owner,
                                                               jobject request) {
    (void)owner;
    jclass request_class = (*environment)->GetObjectClass(environment, request);
    const jfieldID version_field =
        (*environment)->GetFieldID(environment, request_class, "version", SXML_KOTLIN_BYTES);
    const jfieldID features_field =
        version_field == NULL ? NULL
                              : (*environment)->GetFieldID(environment, request_class, "features",
                                                           "[" SXML_KOTLIN_BYTES);
    (*environment)->DeleteLocalRef(environment, request_class);
    if (features_field == NULL) {
        return;
    }
    const char *version = sxml_host_version_text();
    sxml_kotlin_set_bytes(
        environment, (sxml_kotlin_byte_field){.owner = request, .field = version_field},
        (sxml_byte_view){.bytes = (const uint8_t *)version, .byte_count = strlen(version)});
    jclass bytes_class = (*environment)->FindClass(environment, SXML_KOTLIN_BYTES);
    if (bytes_class == NULL) {
        return;
    }
    const uint32_t feature_count = sxml_host_feature_count();
    jobjectArray features =
        (*environment)->NewObjectArray(environment, (jsize)feature_count, bytes_class, NULL);
    (*environment)->DeleteLocalRef(environment, bytes_class);
    for (uint32_t feature_index = 0; features != NULL && feature_index < feature_count;
         feature_index += 1) {
        jbyteArray name = sxml_kotlin_new_bytes(
            environment,
            (sxml_byte_view){.bytes = sxml_host_feature_name_bytes(feature_index),
                             .byte_count = sxml_host_feature_name_byte_count(feature_index)});
        if (name == NULL) {
            break;
        }
        (*environment)->SetObjectArrayElement(environment, features, (jsize)feature_index, name);
        (*environment)->DeleteLocalRef(environment, name);
    }
    if (features != NULL && !(*environment)->ExceptionCheck(environment)) {
        (*environment)->SetObjectField(environment, request, features_field, features);
    }
    (*environment)->DeleteLocalRef(environment, features);
}

/*
 * ProcessorRequest: makes the glue state and the host shim's processor
 * with the request's failing allocation number, feature mask and state
 * (whose resolve answers the resolver), and writes the glue state to the
 * request's processor field; 0 with OUT_OF_MEMORY when out of memory.
 */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_processorCreate(JNIEnv *environment,
                                                                       jclass owner,
                                                                       jobject request) {
    (void)owner;
    sxml_kotlin_field_table table;
    memset(&table, 0, sizeof(table));
    if (!sxml_kotlin_look_up(environment, &table)) {
        return;
    }
    const sxml_allocator allocator = sxml_default_allocator();
    void *memory = NULL;
    if (sxml_allocator_allocate(allocator,
                                (sxml_allocation_request){.byte_count = sizeof(sxml_kotlin_processor),
                                                          .alignment = alignof(sxml_kotlin_processor)},
                                &memory) != SXML_STATUS_OK) {
        sxml_kotlin_write_out_of_memory(environment, request, &table);
        return;
    }
    sxml_kotlin_processor *glue = memory;
    *glue = (sxml_kotlin_processor){
        .processor = NULL, .state = NULL, .environment = environment, .table = table};
    jobject state = (*environment)->GetObjectField(environment, request, table.processor.state);
    glue->state = state == NULL ? NULL : (*environment)->NewGlobalRef(environment, state);
    (*environment)->DeleteLocalRef(environment, state);
    if (glue->state != NULL) {
        const jlong step_limit =
            (*environment)->GetLongField(environment, request, table.processor.step_limit);
        glue->processor = sxml_host_processor_create(&(sxml_host_processor_configuration){
            .failing_allocation_number = (uint32_t)(*environment)->GetIntField(
                environment, request, table.processor.failing_allocation_number),
            .feature_mask =
                (uint32_t)(*environment)->GetIntField(environment, request, table.processor.feature_mask),
            .source_location_policy = (sxml_source_location_policy)(*environment)->GetIntField(
                environment, request, table.processor.locations),
            .maximum_evaluation_step_count = step_limit > 0 ? (uint64_t)step_limit : 0,
            .resolver = {.state = glue, .resolve = sxml_kotlin_resolve}});
    }
    if (glue->processor == NULL) {
        if (glue->state != NULL) {
            (*environment)->DeleteGlobalRef(environment, glue->state);
        }
        sxml_allocator_release(allocator, glue);
        sxml_kotlin_write_out_of_memory(environment, request, &table);
        return;
    }
    (void)sxml_host_set_byte_reader(glue->processor,
                                    &(sxml_host_byte_reader){.state = glue,
                                                             .read = sxml_kotlin_read_chunks,
                                                             .release = sxml_kotlin_release_chunks});
    (*environment)->SetLongField(environment, request, table.request.processor,
                                 sxml_kotlin_handle_of(glue));
}

/* OutputRequest: with a chunkByteCount, the processor's serializations go
   to ProcessorState.routeOutput in chunks of that size; with 0, to the
   processor's output again. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_setOutput(JNIEnv *environment, jclass owner,
                                                                 jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const jint chunk_byte_count =
        (*environment)->GetIntField(environment, request, glue->table.output.chunk_byte_count);
    const sxml_host_output_writer writer = {
        .state = chunk_byte_count > 0 ? glue : NULL,
        .write = chunk_byte_count > 0 ? sxml_kotlin_route_output : NULL};
    (void)sxml_host_set_output(glue->processor,
                               &(sxml_host_output_configuration){
                                   .writer = writer,
                                   .chunk_byte_count =
                                       chunk_byte_count > 0 ? (uint32_t)chunk_byte_count : 0});
}

/* ProcessorRequest: destroys the processor (every handle released before)
   and writes the allocations still live to allocationCount. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_processorDestroy(JNIEnv *environment,
                                                                        jclass owner,
                                                                        jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const uint32_t leaked_allocation_count = sxml_host_processor_destroy(glue->processor);
    (*environment)->DeleteGlobalRef(environment, glue->state);
    const jfieldID allocation_count = glue->table.processor.allocation_count;
    sxml_allocator_release(sxml_default_allocator(), glue);
    (*environment)->SetIntField(environment, request, allocation_count, (jint)leaked_allocation_count);
}

/* ProcessorRequest: writes the live allocation count. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_liveAllocationCount(JNIEnv *environment,
                                                                           jclass owner,
                                                                           jobject request) {
    (void)owner;
    const sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    (*environment)->SetIntField(environment, request, glue->table.processor.allocation_count,
                                (jint)sxml_host_live_allocation_count(glue->processor));
}

/* What a text request's operation is. */
typedef enum sxml_kotlin_text_operation {
    SXML_KOTLIN_TEXT_OPERATION_PARSE,
    SXML_KOTLIN_TEXT_OPERATION_STRING,
} sxml_kotlin_text_operation;

/* TextRequest: parses a document or makes an xs:string. */
static void sxml_kotlin_text_call(JNIEnv *environment, jobject request,
                                  sxml_kotlin_text_operation operation) {
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_text_fields *fields = &glue->table.text;
    jbyteArray text = (*environment)->GetObjectField(environment, request, fields->text);
    jbyteArray uri = (*environment)->GetObjectField(environment, request, fields->uri);
    sxml_kotlin_block block = {.memory = NULL,
                               .byte_count = sxml_kotlin_measure(environment, text) +
                                             sxml_kotlin_measure(environment, uri),
                               .used_byte_count = 0};
    sxml_host_value *value = NULL;
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        const sxml_byte_view text_view = sxml_kotlin_block_copy(environment, &block, text);
        const sxml_byte_view uri_view = sxml_kotlin_block_copy(environment, &block, uri);
        value = operation == SXML_KOTLIN_TEXT_OPERATION_PARSE
                    ? sxml_host_parse(glue->processor,
                                      &(sxml_host_parse_request){.input = text_view,
                                                                 .document_uri = uri_view})
                    : sxml_host_string(glue->processor, &text_view);
        if (!sxml_kotlin_finish(&call, value)) {
            sxml_host_value_release(value);
        }
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, text);
    (*environment)->DeleteLocalRef(environment, uri);
}

JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_parse(JNIEnv *environment, jclass owner,
                                                             jobject request) {
    (void)owner;
    sxml_kotlin_text_call(environment, request, SXML_KOTLIN_TEXT_OPERATION_PARSE);
}

JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_string(JNIEnv *environment, jclass owner,
                                                              jobject request) {
    (void)owner;
    sxml_kotlin_text_call(environment, request, SXML_KOTLIN_TEXT_OPERATION_STRING);
}

typedef struct sxml_kotlin_text_pairs {
    jobjectArray texts;
    size_t pair_count;
} sxml_kotlin_text_pairs;

/* The byte arrays of an array field of owner, in pairs. */
static sxml_kotlin_text_pairs sxml_kotlin_pairs_in(JNIEnv *environment, jobject owner,
                                                   jfieldID field) {
    jobjectArray texts = (*environment)->GetObjectField(environment, owner, field);
    const size_t text_count =
        texts == NULL ? 0 : (size_t)(*environment)->GetArrayLength(environment, texts);
    return (sxml_kotlin_text_pairs){.texts = texts, .pair_count = text_count / 2};
}

static sxml_kotlin_text_pairs sxml_kotlin_pairs_of(const sxml_kotlin_call *call, jfieldID field) {
    return sxml_kotlin_pairs_in(call->environment, call->request, field);
}

/* The rounded bytes of every text of pairs. */
static size_t sxml_kotlin_measure_pairs(JNIEnv *environment, sxml_kotlin_text_pairs pairs) {
    size_t byte_count = 0;
    for (size_t text_index = 0; text_index < pairs.pair_count * 2; text_index += 1) {
        jbyteArray text =
            (*environment)->GetObjectArrayElement(environment, pairs.texts, (jsize)text_index);
        byte_count += sxml_kotlin_measure(environment, text);
        (*environment)->DeleteLocalRef(environment, text);
    }
    return byte_count;
}

/* Where to copy pairs: a block, and the views to write (2 per pair). */
typedef struct sxml_kotlin_pair_target {
    sxml_kotlin_block *block;
    sxml_byte_view *views;
} sxml_kotlin_pair_target;

/* Copies every text of pairs into the target's block, writing its views. */
static void sxml_kotlin_copy_pairs(JNIEnv *environment, sxml_kotlin_text_pairs pairs,
                                   sxml_kotlin_pair_target target) {
    for (size_t text_index = 0; text_index < pairs.pair_count * 2; text_index += 1) {
        jbyteArray text =
            (*environment)->GetObjectArrayElement(environment, pairs.texts, (jsize)text_index);
        target.views[text_index] = sxml_kotlin_block_copy(environment, target.block, text);
        (*environment)->DeleteLocalRef(environment, text);
    }
}

/* Takes view_count views from the block, each the empty view, and copies
   the texts of pairs into the first ones (names that may be absent). */
typedef struct sxml_kotlin_view_request {
    sxml_kotlin_text_pairs pairs;
    size_t view_count;
} sxml_kotlin_view_request;

static sxml_byte_view *sxml_kotlin_take_views(JNIEnv *environment, sxml_kotlin_block *block,
                                              sxml_kotlin_view_request request) {
    sxml_byte_view *views = sxml_kotlin_block_take(block, request.view_count * sizeof(sxml_byte_view));
    for (size_t view_index = 0; view_index < request.view_count; view_index += 1) {
        views[view_index] = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    }
    sxml_kotlin_text_pairs pairs = request.pairs;
    if (pairs.pair_count * 2 > request.view_count) {
        pairs.pair_count = request.view_count / 2;
    }
    sxml_kotlin_copy_pairs(environment, pairs,
                           (sxml_kotlin_pair_target){.block = block, .views = views});
    return views;
}

/* ----------------------------------------------------- Handles, bindings */

/* The value handles of a long array, as the host shim's array of values;
   the block holds measure_handles bytes for it. */
static size_t sxml_kotlin_measure_handles(JNIEnv *environment, jlongArray handles) {
    const size_t handle_count =
        handles == NULL ? 0 : (size_t)(*environment)->GetArrayLength(environment, handles);
    return sxml_kotlin_rounded(handle_count * sizeof(void *));
}

static const sxml_host_value **sxml_kotlin_copy_handles(JNIEnv *environment, jlongArray handles,
                                                        sxml_kotlin_block *block) {
    const jsize handle_count =
        handles == NULL ? 0 : (*environment)->GetArrayLength(environment, handles);
    const sxml_host_value **values =
        (const sxml_host_value **)sxml_kotlin_block_take(block, (size_t)handle_count * sizeof(void *));
    for (jsize handle_index = 0; handle_index < handle_count; handle_index += 1) {
        jlong handle = 0;
        (*environment)->GetLongArrayRegion(environment, handles, handle_index, 1, &handle);
        values[handle_index] = (const sxml_host_value *)(intptr_t)handle;
    }
    return values;
}

/* A NativeBindings field of a request: the object, its names and values. */
typedef struct sxml_kotlin_bindings {
    jobject owner;
    sxml_kotlin_text_pairs names;
    jlongArray values;
    size_t binding_count;
} sxml_kotlin_bindings;

static sxml_kotlin_bindings sxml_kotlin_bindings_of(const sxml_kotlin_call *call, jfieldID field) {
    JNIEnv *environment = call->environment;
    const sxml_kotlin_binding_fields *fields = &call->glue->table.bindings;
    sxml_kotlin_bindings bindings = {
        .owner = (*environment)->GetObjectField(environment, call->request, field),
        .names = {.texts = NULL, .pair_count = 0},
        .values = NULL,
        .binding_count = 0};
    if (bindings.owner == NULL) {
        return bindings;
    }
    bindings.names = sxml_kotlin_pairs_in(environment, bindings.owner, fields->names);
    bindings.values = (*environment)->GetObjectField(environment, bindings.owner, fields->values);
    const size_t value_count = bindings.values == NULL
                                   ? 0
                                   : (size_t)(*environment)->GetArrayLength(environment,
                                                                            bindings.values);
    bindings.binding_count =
        bindings.names.pair_count < value_count ? bindings.names.pair_count : value_count;
    return bindings;
}

/* The bytes of the binding list and its names. */
static size_t sxml_kotlin_measure_bindings(JNIEnv *environment,
                                           const sxml_kotlin_bindings *bindings) {
    return sxml_kotlin_rounded(bindings->binding_count * sizeof(sxml_host_binding)) +
           sxml_kotlin_measure_pairs(environment, bindings->names);
}

/* The bindings as the host shim's list, copied into the block. */
static sxml_host_binding_list sxml_kotlin_copy_bindings(JNIEnv *environment,
                                                        const sxml_kotlin_bindings *bindings,
                                                        sxml_kotlin_block *block) {
    sxml_host_binding *list =
        sxml_kotlin_block_take(block, bindings->binding_count * sizeof(sxml_host_binding));
    for (size_t binding_index = 0; binding_index < bindings->binding_count; binding_index += 1) {
        jbyteArray namespace_uri = (*environment)->GetObjectArrayElement(
            environment, bindings->names.texts, (jsize)(2 * binding_index));
        jbyteArray local_name = (*environment)->GetObjectArrayElement(
            environment, bindings->names.texts, (jsize)(2 * binding_index + 1));
        jlong handle = 0;
        (*environment)->GetLongArrayRegion(environment, bindings->values, (jsize)binding_index, 1,
                                           &handle);
        list[binding_index] = (sxml_host_binding){
            .name = {.namespace_uri = sxml_kotlin_block_copy(environment, block, namespace_uri),
                     .local_name = sxml_kotlin_block_copy(environment, block, local_name)},
            .value = (const sxml_host_value *)(intptr_t)handle};
        (*environment)->DeleteLocalRef(environment, namespace_uri);
        (*environment)->DeleteLocalRef(environment, local_name);
    }
    return (sxml_host_binding_list){.bindings = list, .binding_count = bindings->binding_count};
}

/* Deletes the local references of bindings. */
static void sxml_kotlin_bindings_delete(JNIEnv *environment, const sxml_kotlin_bindings *bindings) {
    (*environment)->DeleteLocalRef(environment, bindings->names.texts);
    (*environment)->DeleteLocalRef(environment, bindings->values);
    (*environment)->DeleteLocalRef(environment, bindings->owner);
}

/* What a compile request compiles. */
typedef enum sxml_kotlin_compile_operation {
    SXML_KOTLIN_COMPILE_OPERATION_XPATH,
    SXML_KOTLIN_COMPILE_OPERATION_QUERY,
} sxml_kotlin_compile_operation;

/* The texts of a CompileRequest, copied into the block. */
typedef struct sxml_kotlin_compile_texts {
    sxml_byte_view expression_text;
    sxml_byte_view base_uri;
    const sxml_host_namespace *namespaces;
    size_t namespace_count;
    const sxml_host_variable *variables;
    size_t variable_count;
} sxml_kotlin_compile_texts;

/* Compiles the copied texts as operation says, and writes the handle (for
   a query also isUpdating) into the request. */
static void sxml_kotlin_compile_copied(const sxml_kotlin_call *call,
                                       const sxml_kotlin_compile_texts *texts,
                                       sxml_kotlin_compile_operation operation) {
    JNIEnv *environment = call->environment;
    sxml_host_processor *processor = call->glue->processor;
    if (operation == SXML_KOTLIN_COMPILE_OPERATION_XPATH) {
        sxml_host_expression *expression = sxml_host_compile(
            processor, &(sxml_host_compile_request){.expression_text = texts->expression_text,
                                                    .static_base_uri = texts->base_uri,
                                                    .namespaces = texts->namespaces,
                                                    .namespace_count = texts->namespace_count,
                                                    .variables = texts->variables,
                                                    .variable_count = texts->variable_count});
        if (!sxml_kotlin_finish(call, expression)) {
            sxml_host_expression_destroy(expression);
        }
        return;
    }
    sxml_host_query *query = sxml_host_query_compile(
        processor, &(sxml_host_query_compile_request){.query_text = texts->expression_text,
                                                      .static_base_uri = texts->base_uri,
                                                      .namespaces = texts->namespaces,
                                                      .namespace_count = texts->namespace_count});
    if (query != NULL && !(*environment)->ExceptionCheck(environment)) {
        (*environment)->SetBooleanField(environment, call->request,
                                        call->glue->table.compile.is_updating,
                                        sxml_host_query_is_updating(query) != 0 ? JNI_TRUE
                                                                                : JNI_FALSE);
    }
    if (!sxml_kotlin_finish(call, query)) {
        sxml_host_query_destroy(query);
    }
}

/* CompileRequest: compiles an XPath expression with its namespaces and
   external variables (sxml_host_compile), or an XQuery main module with
   its namespaces (sxml_host_query_compile). */
static void sxml_kotlin_compile_call(JNIEnv *environment, jobject request,
                                     sxml_kotlin_compile_operation operation) {
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_compile_fields *fields = &glue->table.compile;
    jbyteArray expression_text =
        (*environment)->GetObjectField(environment, request, fields->expression_text);
    jbyteArray base_uri = (*environment)->GetObjectField(environment, request, fields->base_uri);
    const sxml_kotlin_text_pairs namespaces = sxml_kotlin_pairs_of(&call, fields->namespaces);
    const sxml_kotlin_text_pairs variables = sxml_kotlin_pairs_of(&call, fields->variables);
    /* sxml_host_namespace and sxml_host_variable are two byte views each,
       which the copies write in place. */
    _Static_assert(sizeof(sxml_host_namespace) == 2 * sizeof(sxml_byte_view), "namespace: 2 views");
    _Static_assert(sizeof(sxml_host_variable) == 2 * sizeof(sxml_byte_view), "variable: 2 views");
    const size_t namespace_byte_count = namespaces.pair_count * sizeof(sxml_host_namespace);
    const size_t variable_byte_count = variables.pair_count * sizeof(sxml_host_variable);
    sxml_kotlin_block block = {
        .memory = NULL,
        .byte_count = sxml_kotlin_rounded(namespace_byte_count) +
                      sxml_kotlin_rounded(variable_byte_count) +
                      sxml_kotlin_measure(environment, expression_text) +
                      sxml_kotlin_measure(environment, base_uri) +
                      sxml_kotlin_measure_pairs(environment, namespaces) +
                      sxml_kotlin_measure_pairs(environment, variables),
        .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        sxml_host_namespace *namespace_list = sxml_kotlin_block_take(&block, namespace_byte_count);
        sxml_host_variable *variable_list = sxml_kotlin_block_take(&block, variable_byte_count);
        const sxml_kotlin_compile_texts texts = {
            .expression_text = sxml_kotlin_block_copy(environment, &block, expression_text),
            .base_uri = sxml_kotlin_block_copy(environment, &block, base_uri),
            .namespaces = namespace_list,
            .namespace_count = namespaces.pair_count,
            .variables = variable_list,
            .variable_count = variables.pair_count};
        sxml_kotlin_copy_pairs(
            environment, namespaces,
            (sxml_kotlin_pair_target){.block = &block, .views = (sxml_byte_view *)namespace_list});
        sxml_kotlin_copy_pairs(
            environment, variables,
            (sxml_kotlin_pair_target){.block = &block, .views = (sxml_byte_view *)variable_list});
        sxml_kotlin_compile_copied(&call, &texts, operation);
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, expression_text);
    (*environment)->DeleteLocalRef(environment, base_uri);
    (*environment)->DeleteLocalRef(environment, namespaces.texts);
    (*environment)->DeleteLocalRef(environment, variables.texts);
}

JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_compile(JNIEnv *environment, jclass owner,
                                                               jobject request) {
    (void)owner;
    sxml_kotlin_compile_call(environment, request, SXML_KOTLIN_COMPILE_OPERATION_XPATH);
}

/* EvaluateRequest: evaluates an expression with a context value and one
   value (or 0, unbound) per variable (sxml_host_evaluate). */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_evaluate(JNIEnv *environment, jclass owner,
                                                                jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_evaluate_fields *fields = &glue->table.evaluate;
    sxml_host_expression *expression = sxml_kotlin_pointer_of(environment, request, fields->expression);
    const sxml_host_value *context = sxml_kotlin_pointer_of(environment, request, fields->context);
    jlongArray handles = (*environment)->GetObjectField(environment, request, fields->variable_values);
    const jsize value_count = handles == NULL ? 0 : (*environment)->GetArrayLength(environment, handles);
    sxml_kotlin_block block = {.memory = NULL,
                               .byte_count = sxml_kotlin_measure_handles(environment, handles),
                               .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        const sxml_host_value **values = sxml_kotlin_copy_handles(environment, handles, &block);
        sxml_host_value *result = sxml_host_evaluate(
            expression, &(sxml_host_evaluate_request){.context_value = context,
                                                      .variable_values = values,
                                                      .variable_value_count = (size_t)value_count});
        if (!sxml_kotlin_finish(&call, result)) {
            sxml_host_value_release(result);
        }
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, handles);
}

/* SerializeRequest: serializes a value, adaptively or with an options map
   (sxml_host_serialize), and writes the text to output. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_serialize(JNIEnv *environment,
                                                                 jclass owner, jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_serialize_fields *fields = &glue->table.serialize;
    const sxml_host_serialize_request serialize_request = {
        .value = sxml_kotlin_pointer_of(environment, request, fields->value),
        .options = sxml_kotlin_pointer_of(environment, request, fields->options)};
    if (sxml_host_serialize(glue->processor, &serialize_request) != SXML_STATUS_OK) {
        sxml_kotlin_write_error(&call);
        return;
    }
    sxml_kotlin_set_bytes(environment,
                          (sxml_kotlin_byte_field){.owner = request, .field = fields->output},
                          *sxml_host_output_of(glue->processor));
}

/* ------------------------------------------------------------------ XQuery */

/* CompileRequest: compiles an XQuery main module (sxml_host_query_compile)
   and writes isUpdating. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_queryCompile(JNIEnv *environment,
                                                                    jclass owner,
                                                                    jobject request) {
    (void)owner;
    sxml_kotlin_compile_call(environment, request, SXML_KOTLIN_COMPILE_OPERATION_QUERY);
}

/* QueryEvaluateRequest: evaluates a query with a context value and
   external variables (sxml_host_query_evaluate), and writes its side
   results: updated trees, put documents and messages. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_queryEvaluate(JNIEnv *environment,
                                                                     jclass owner,
                                                                     jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_query_evaluate_fields *fields = &glue->table.query_evaluate;
    sxml_host_query *query = sxml_kotlin_pointer_of(environment, request, fields->query);
    const sxml_kotlin_bindings variables = sxml_kotlin_bindings_of(&call, fields->variables);
    sxml_kotlin_block block = {.memory = NULL,
                               .byte_count = sxml_kotlin_measure_bindings(environment, &variables),
                               .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        sxml_host_query_evaluate_request evaluate_request = {
            .context_value = sxml_kotlin_pointer_of(environment, request, fields->context),
            .variables = sxml_kotlin_copy_bindings(environment, &variables, &block),
            .accepts_put_documents =
                (*environment)->GetBooleanField(environment, request, fields->accepts_put_documents)
                    ? 1
                    : 0,
            .side_results = {.side_results = NULL, .side_result_count = 0}};
        sxml_host_value *result = sxml_host_query_evaluate(query, &evaluate_request);
        if (!sxml_kotlin_finish_with_side_results(&call, result, evaluate_request.side_results)) {
            sxml_host_value_release(result);
        }
    }
    sxml_host_release(glue->processor, block.memory);
    sxml_kotlin_bindings_delete(environment, &variables);
}

/* QuerySerializeRequest: serializes a value with the query's output
   declarations (sxml_host_query_serialize), and writes the text to
   output. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_querySerialize(JNIEnv *environment,
                                                                      jclass owner,
                                                                      jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_serialize_fields *fields = &glue->table.serialize;
    sxml_host_query *query =
        sxml_kotlin_pointer_of(environment, request, glue->table.query_serialize.query);
    const sxml_host_value *value = sxml_kotlin_pointer_of(environment, request, fields->value);
    if (sxml_host_query_serialize(query, value) != SXML_STATUS_OK) {
        sxml_kotlin_write_error(&call);
        return;
    }
    sxml_kotlin_set_bytes(environment,
                          (sxml_kotlin_byte_field){.owner = request, .field = fields->output},
                          *sxml_host_output_of(glue->processor));
}

/* -------------------------------------------------------------------- XSLT */

/* StylesheetCompileRequest: compiles a stylesheet with its static
   parameters (sxml_host_stylesheet_compile). */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_stylesheetCompile(JNIEnv *environment,
                                                                         jclass owner,
                                                                         jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_stylesheet_compile_fields *fields = &glue->table.stylesheet_compile;
    jbyteArray text = (*environment)->GetObjectField(environment, request, fields->stylesheet_text);
    jbyteArray base_uri = (*environment)->GetObjectField(environment, request, fields->base_uri);
    const sxml_kotlin_bindings parameters = sxml_kotlin_bindings_of(&call, fields->static_parameters);
    sxml_kotlin_block block = {.memory = NULL,
                               .byte_count = sxml_kotlin_measure(environment, text) +
                                             sxml_kotlin_measure(environment, base_uri) +
                                             sxml_kotlin_measure_bindings(environment, &parameters),
                               .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        const sxml_host_stylesheet_compile_request compile_request = {
            .stylesheet_text = sxml_kotlin_block_copy(environment, &block, text),
            .static_base_uri = sxml_kotlin_block_copy(environment, &block, base_uri),
            .static_parameters = sxml_kotlin_copy_bindings(environment, &parameters, &block)};
        sxml_host_stylesheet *stylesheet =
            sxml_host_stylesheet_compile(glue->processor, &compile_request);
        if (!sxml_kotlin_finish(&call, stylesheet)) {
            sxml_host_stylesheet_destroy(stylesheet);
        }
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, text);
    (*environment)->DeleteLocalRef(environment, base_uri);
    sxml_kotlin_bindings_delete(environment, &parameters);
}

/* The arrays a TransformRequest holds, read before the block is
   measured. */
typedef struct sxml_kotlin_transform_arrays {
    sxml_kotlin_bindings stylesheet_parameters;
    sxml_kotlin_bindings template_parameters;
    sxml_kotlin_bindings tunnel_parameters;
    jlongArray function_arguments;
    jbyteArray base_output_uri;
    jbyteArray streamed_source_uri;
    /* Initial mode, template and function: namespace URI and local name. */
    sxml_kotlin_text_pairs names;
} sxml_kotlin_transform_arrays;

/* The three names of a transform request. */
enum { SXML_KOTLIN_TRANSFORM_NAME_VIEW_COUNT = 6 };

static sxml_kotlin_transform_arrays sxml_kotlin_transform_arrays_of(const sxml_kotlin_call *call) {
    JNIEnv *environment = call->environment;
    const sxml_kotlin_transform_fields *fields = &call->glue->table.transform;
    return (sxml_kotlin_transform_arrays){
        .stylesheet_parameters = sxml_kotlin_bindings_of(call, fields->stylesheet_parameters),
        .template_parameters = sxml_kotlin_bindings_of(call, fields->template_parameters),
        .tunnel_parameters = sxml_kotlin_bindings_of(call, fields->tunnel_parameters),
        .function_arguments =
            (*environment)->GetObjectField(environment, call->request, fields->function_arguments),
        .base_output_uri =
            (*environment)->GetObjectField(environment, call->request, fields->base_output_uri),
        .streamed_source_uri =
            (*environment)->GetObjectField(environment, call->request, fields->streamed_source_uri),
        .names = sxml_kotlin_pairs_of(call, fields->names)};
}

static size_t sxml_kotlin_measure_transform(JNIEnv *environment,
                                            const sxml_kotlin_transform_arrays *arrays) {
    return sxml_kotlin_measure_bindings(environment, &arrays->stylesheet_parameters) +
           sxml_kotlin_measure_bindings(environment, &arrays->template_parameters) +
           sxml_kotlin_measure_bindings(environment, &arrays->tunnel_parameters) +
           sxml_kotlin_measure_handles(environment, arrays->function_arguments) +
           sxml_kotlin_measure(environment, arrays->base_output_uri) +
           sxml_kotlin_measure(environment, arrays->streamed_source_uri) +
           sxml_kotlin_rounded(SXML_KOTLIN_TRANSFORM_NAME_VIEW_COUNT * sizeof(sxml_byte_view)) +
           sxml_kotlin_measure_pairs(environment, arrays->names);
}

static void sxml_kotlin_transform_arrays_delete(JNIEnv *environment,
                                                const sxml_kotlin_transform_arrays *arrays) {
    sxml_kotlin_bindings_delete(environment, &arrays->stylesheet_parameters);
    sxml_kotlin_bindings_delete(environment, &arrays->template_parameters);
    sxml_kotlin_bindings_delete(environment, &arrays->tunnel_parameters);
    (*environment)->DeleteLocalRef(environment, arrays->function_arguments);
    (*environment)->DeleteLocalRef(environment, arrays->base_output_uri);
    (*environment)->DeleteLocalRef(environment, arrays->streamed_source_uri);
    (*environment)->DeleteLocalRef(environment, arrays->names.texts);
}

/* The host shim's transform request of a TransformRequest, its arrays
   copied into the block. */
typedef struct sxml_kotlin_transform_source {
    const sxml_kotlin_call *call;
    const sxml_kotlin_transform_arrays *arrays;
} sxml_kotlin_transform_source;

static sxml_host_transform_request sxml_kotlin_transform_request_of(
    sxml_kotlin_transform_source source, sxml_kotlin_block *block) {
    JNIEnv *environment = source.call->environment;
    jobject request = source.call->request;
    const sxml_kotlin_transform_fields *fields = &source.call->glue->table.transform;
    const sxml_kotlin_transform_arrays *arrays = source.arrays;
    const sxml_byte_view *names = sxml_kotlin_take_views(
        environment, block,
        (sxml_kotlin_view_request){.pairs = arrays->names,
                                   .view_count = SXML_KOTLIN_TRANSFORM_NAME_VIEW_COUNT});
    const jsize argument_count = arrays->function_arguments == NULL
                                     ? 0
                                     : (*environment)->GetArrayLength(environment,
                                                                      arrays->function_arguments);
    return (sxml_host_transform_request){
        .global_context_item = sxml_kotlin_pointer_of(environment, request, fields->global_context_item),
        .initial_match_selection =
            sxml_kotlin_pointer_of(environment, request, fields->initial_match_selection),
        .stylesheet_parameters =
            sxml_kotlin_copy_bindings(environment, &arrays->stylesheet_parameters, block),
        .template_parameters =
            sxml_kotlin_copy_bindings(environment, &arrays->template_parameters, block),
        .tunnel_parameters = sxml_kotlin_copy_bindings(environment, &arrays->tunnel_parameters, block),
        .function_arguments =
            sxml_kotlin_copy_handles(environment, arrays->function_arguments, block),
        .function_argument_count = (size_t)argument_count,
        .base_output_uri = sxml_kotlin_block_copy(environment, block, arrays->base_output_uri),
        .serialization_options =
            sxml_kotlin_pointer_of(environment, request, fields->serialization_options),
        .initial_mode = {.namespace_uri = names[0], .local_name = names[1]},
        .initial_template = {.namespace_uri = names[2], .local_name = names[3]},
        .initial_function = {.namespace_uri = names[4], .local_name = names[5]},
        .invocation_kind =
            (uint32_t)(*environment)->GetIntField(environment, request, fields->invocation_kind),
        .result_delivery =
            (uint32_t)(*environment)->GetIntField(environment, request, fields->result_delivery),
        .result_document_delivery = (uint32_t)(*environment)->GetIntField(
            environment, request, fields->result_document_delivery),
        .selects_unnamed_mode =
            (*environment)->GetBooleanField(environment, request, fields->selects_unnamed_mode) ? 1
                                                                                               : 0,
        .side_results = {.side_results = NULL, .side_result_count = 0},
        .streamed_source_uri =
            sxml_kotlin_block_copy(environment, block, arrays->streamed_source_uri)};
}

/* TransformRequest: runs one transformation (sxml_host_stylesheet_transform),
   writes the principal result (a value handle, and output when it is
   serialized) and the side results: result documents and messages. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_transform(JNIEnv *environment, jclass owner,
                                                                 jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_transform_fields *fields = &glue->table.transform;
    sxml_host_stylesheet *stylesheet = sxml_kotlin_pointer_of(environment, request, fields->stylesheet);
    const sxml_kotlin_transform_arrays arrays = sxml_kotlin_transform_arrays_of(&call);
    sxml_kotlin_block block = {.memory = NULL,
                               .byte_count = sxml_kotlin_measure_transform(environment, &arrays),
                               .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        sxml_host_transform_request transform_request = sxml_kotlin_transform_request_of(
            (sxml_kotlin_transform_source){.call = &call, .arrays = &arrays}, &block);
        sxml_host_value *result = sxml_host_stylesheet_transform(stylesheet, &transform_request);
        if (result != NULL &&
            transform_request.result_delivery == (uint32_t)SXML_XSLT_RESULT_DELIVERY_SERIALIZED) {
            sxml_kotlin_set_bytes(environment,
                                  (sxml_kotlin_byte_field){.owner = request, .field = fields->output},
                                  *sxml_host_output_of(glue->processor));
        }
        if (!sxml_kotlin_finish_with_side_results(&call, result, transform_request.side_results)) {
            sxml_host_value_release(result);
        }
    }
    sxml_host_release(glue->processor, block.memory);
    sxml_kotlin_transform_arrays_delete(environment, &arrays);
}

/* --------------------------------------------------------------------- XSD */

/* Compiles the copied schema documents into schema and writes the
   outcome: the handle, or the error (schema then destroyed); the reports
   either way. */
static void sxml_kotlin_schema_compile_copied(const sxml_kotlin_call *call, sxml_host_schema *schema,
                                              sxml_host_schema_compile_request *compile_request) {
    const uint32_t status = sxml_host_schema_compile(schema, compile_request);
    const sxml_host_schema *handle = status == SXML_STATUS_OK ? schema : NULL;
    const bool is_kept =
        sxml_kotlin_finish_with_side_results(call, handle, compile_request->side_results);
    if (handle == NULL || !is_kept) {
        sxml_host_schema_destroy(schema);
    }
}

/* SchemaCompileRequest: makes a schema and compiles its documents (text
   and URI in pairs; a null text is a URI the resolver delivers) into it
   (sxml_host_schema_compile); writes every report as a side result. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_schemaCompile(JNIEnv *environment,
                                                                     jclass owner,
                                                                     jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_schema_compile_fields *fields = &glue->table.schema_compile;
    const sxml_kotlin_text_pairs documents = sxml_kotlin_pairs_of(&call, fields->documents);
    jbyteArray base_uri = (*environment)->GetObjectField(environment, request, fields->base_uri);
    /* sxml_host_schema_document is two byte views, which the copies write
       in place; a null text stays the NULL view (RESOLVED). */
    _Static_assert(sizeof(sxml_host_schema_document) == 2 * sizeof(sxml_byte_view),
                   "schema document: 2 views");
    const size_t document_byte_count = documents.pair_count * sizeof(sxml_host_schema_document);
    sxml_kotlin_block block = {.memory = NULL,
                               .byte_count = sxml_kotlin_rounded(document_byte_count) +
                                             sxml_kotlin_measure_pairs(environment, documents) +
                                             sxml_kotlin_measure(environment, base_uri),
                               .used_byte_count = 0};
    sxml_host_schema *schema = sxml_host_schema_create(glue->processor);
    if (schema == NULL || !sxml_kotlin_block_allocate(&call, &block)) {
        sxml_host_schema_destroy(schema);
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        sxml_host_schema_document *document_list = sxml_kotlin_block_take(&block, document_byte_count);
        sxml_kotlin_copy_pairs(
            environment, documents,
            (sxml_kotlin_pair_target){.block = &block, .views = (sxml_byte_view *)document_list});
        sxml_host_schema_compile_request compile_request = {
            .documents = document_list,
            .document_count = documents.pair_count,
            .base_uri = sxml_kotlin_block_copy(environment, &block, base_uri),
            .side_results = {.side_results = NULL, .side_result_count = 0}};
        sxml_kotlin_schema_compile_copied(&call, schema, &compile_request);
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, documents.texts);
    (*environment)->DeleteLocalRef(environment, base_uri);
}

/* Validates with the copied texts and writes the outcome: the validated
   copy, or the error when validation failed (none when the input is only
   invalid), the validity and the reports. */
static void sxml_kotlin_validate_copied(const sxml_kotlin_call *call, sxml_host_schema *schema,
                                        sxml_host_validate_request *validate_request) {
    JNIEnv *environment = call->environment;
    sxml_host_value *result = sxml_host_schema_validate(schema, validate_request);
    if (!(*environment)->ExceptionCheck(environment)) {
        (*environment)->SetIntField(environment, call->request, call->glue->table.validate.validity,
                                    (jint)validate_request->validity);
    }
    const bool has_failed =
        result == NULL && sxml_host_error_of(call->glue->processor)->status != SXML_STATUS_OK;
    const bool is_written =
        result != NULL || has_failed
            ? sxml_kotlin_finish_with_side_results(call, result, validate_request->side_results)
            : sxml_kotlin_write_side_results(call, validate_request->side_results);
    if (!is_written) {
        sxml_host_value_release(result);
    }
}

/* ValidateRequest: validates a node, or XML text parsed and validated in
   one pass (sxml_host_schema_validate). */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_schemaValidate(JNIEnv *environment,
                                                                      jclass owner,
                                                                      jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_validate_fields *fields = &glue->table.validate;
    jbyteArray text = (*environment)->GetObjectField(environment, request, fields->text);
    jbyteArray document_uri = (*environment)->GetObjectField(environment, request, fields->document_uri);
    const sxml_kotlin_text_pairs type = sxml_kotlin_pairs_of(&call, fields->governing_type);
    sxml_kotlin_block block = {
        .memory = NULL,
        .byte_count = sxml_kotlin_measure(environment, text) +
                      sxml_kotlin_measure(environment, document_uri) +
                      sxml_kotlin_rounded(2 * sizeof(sxml_byte_view)) +
                      sxml_kotlin_measure_pairs(environment, type),
        .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        const sxml_byte_view *type_name = sxml_kotlin_take_views(
            environment, &block, (sxml_kotlin_view_request){.pairs = type, .view_count = 2});
        sxml_host_validate_request validate_request = {
            .node = sxml_kotlin_pointer_of(environment, request, fields->node),
            .text = sxml_kotlin_block_copy(environment, &block, text),
            .document_uri = sxml_kotlin_block_copy(environment, &block, document_uri),
            .validation_mode =
                (uint32_t)(*environment)->GetIntField(environment, request, fields->validation_mode),
            .governing_type = {.namespace_uri = type_name[0], .local_name = type_name[1]},
            .validity = 0,
            .side_results = {.side_results = NULL, .side_result_count = 0}};
        sxml_kotlin_validate_copied(&call, sxml_kotlin_pointer_of(environment, request, fields->schema),
                                    &validate_request);
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, text);
    (*environment)->DeleteLocalRef(environment, document_uri);
    (*environment)->DeleteLocalRef(environment, type.texts);
}

/* --------------------------------------------------------------------- EXI */

/* Reads sxml_host_exi_options from an ExiRequest. */
static sxml_host_exi_options sxml_kotlin_exi_options_of(const sxml_kotlin_call *call,
                                                        uint32_t flags) {
    JNIEnv *environment = call->environment;
    jobject request = call->request;
    const sxml_kotlin_exi_fields *fields = &call->glue->table.exi;
    return (sxml_host_exi_options){
        .alignment = (uint32_t)(*environment)->GetIntField(environment, request, fields->alignment),
        .preserves_comments = (flags & SXML_KOTLIN_EXI_PRESERVE_COMMENTS) != 0 ? 1U : 0U,
        .preserves_processing_instructions = (flags & SXML_KOTLIN_EXI_PRESERVE_PI) != 0 ? 1U : 0U,
        .preserves_dtd = (flags & SXML_KOTLIN_EXI_PRESERVE_DTD) != 0 ? 1U : 0U,
        .preserves_prefixes = (flags & SXML_KOTLIN_EXI_PRESERVE_PREFIXES) != 0 ? 1U : 0U,
        .preserves_lexical_values =
            (flags & SXML_KOTLIN_EXI_PRESERVE_LEXICAL_VALUES) != 0 ? 1U : 0U,
        .is_fragment = (flags & SXML_KOTLIN_EXI_IS_FRAGMENT) != 0 ? 1U : 0U,
        .is_strict = (flags & SXML_KOTLIN_EXI_IS_STRICT) != 0 ? 1U : 0U,
        .allows_self_contained = (flags & SXML_KOTLIN_EXI_ALLOWS_SELF_CONTAINED) != 0 ? 1U : 0U,
        .has_block_size = (flags & SXML_KOTLIN_EXI_HAS_BLOCK_SIZE) != 0 ? 1U : 0U,
        .block_size =
            (uint32_t)(*environment)->GetIntField(environment, request, fields->block_size),
        .has_value_max_length = (flags & SXML_KOTLIN_EXI_HAS_VALUE_MAX_LENGTH) != 0 ? 1U : 0U,
        .value_max_length =
            (uint32_t)(*environment)->GetIntField(environment, request, fields->value_max_length),
        .has_value_partition_capacity =
            (flags & SXML_KOTLIN_EXI_HAS_VALUE_PARTITION_CAPACITY) != 0 ? 1U : 0U,
        .value_partition_capacity = (uint32_t)(*environment)->GetIntField(
            environment, request, fields->value_partition_capacity),
        .schema = sxml_kotlin_pointer_of(environment, request, fields->schema)};
}

/* ExiRequest: encodes a document or element node as an EXI byte stream
   (sxml_host_exi_encode) and writes the bytes to output. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_exiEncode(JNIEnv *environment, jclass owner,
                                                                 jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_exi_fields *fields = &glue->table.exi;
    const uint32_t flags =
        (uint32_t)(*environment)->GetIntField(environment, request, fields->flags);
    jobjectArray names =
        (*environment)->GetObjectField(environment, request, fields->self_contained_names);
    const size_t name_count =
        names == NULL ? 0 : (size_t)(*environment)->GetArrayLength(environment, names);
    size_t name_bytes = sxml_kotlin_rounded(name_count * sizeof(sxml_byte_view));
    for (size_t name_index = 0; name_index < name_count; name_index += 1) {
        jbyteArray item =
            (*environment)->GetObjectArrayElement(environment, names, (jsize)name_index);
        name_bytes += sxml_kotlin_measure(environment, item);
        (*environment)->DeleteLocalRef(environment, item);
    }
    sxml_kotlin_block block = {.memory = NULL, .byte_count = name_bytes, .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        sxml_byte_view *name_views =
            sxml_kotlin_block_take(&block, name_count * sizeof(sxml_byte_view));
        for (size_t name_index = 0; name_index < name_count; name_index += 1) {
            jbyteArray item =
                (*environment)->GetObjectArrayElement(environment, names, (jsize)name_index);
            name_views[name_index] = sxml_kotlin_block_copy(environment, &block, item);
            (*environment)->DeleteLocalRef(environment, item);
        }
        const sxml_host_exi_encode_request encode_request = {
            .node = sxml_kotlin_pointer_of(environment, request, fields->node),
            .options = sxml_kotlin_exi_options_of(&call, flags),
            .includes_cookie = (flags & SXML_KOTLIN_EXI_INCLUDES_COOKIE) != 0 ? 1U : 0U,
            .includes_options = (flags & SXML_KOTLIN_EXI_INCLUDES_OPTIONS) != 0 ? 1U : 0U,
            .is_canonical = (flags & SXML_KOTLIN_EXI_IS_CANONICAL) != 0 ? 1U : 0U,
            .includes_schema_identifier =
                (flags & SXML_KOTLIN_EXI_INCLUDES_SCHEMA_ID) != 0 ? 1U : 0U,
            .omits_options_document =
                (flags & SXML_KOTLIN_EXI_OMITS_OPTIONS_DOCUMENT) != 0 ? 1U : 0U,
            .uses_utc_time = (flags & SXML_KOTLIN_EXI_USES_UTC_TIME) != 0 ? 1U : 0U,
            .self_contained_names = name_views,
            .self_contained_name_count = (uint32_t)name_count};
        if (sxml_host_exi_encode(glue->processor, &encode_request) != SXML_STATUS_OK) {
            sxml_kotlin_write_error(&call);
        } else {
            sxml_kotlin_set_bytes(environment,
                                  (sxml_kotlin_byte_field){.owner = request, .field = fields->output},
                                  *sxml_host_output_of(glue->processor));
        }
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, names);
}

/* ExiRequest: decodes an EXI byte stream (sxml_host_exi_parse) and returns
   its document node in handle. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_exiParse(JNIEnv *environment, jclass owner,
                                                                jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_exi_fields *fields = &glue->table.exi;
    const uint32_t flags =
        (uint32_t)(*environment)->GetIntField(environment, request, fields->flags);
    jbyteArray data = (*environment)->GetObjectField(environment, request, fields->data);
    jbyteArray uri = (*environment)->GetObjectField(environment, request, fields->uri);
    sxml_kotlin_block block = {.memory = NULL,
                               .byte_count = sxml_kotlin_measure(environment, data) +
                                             sxml_kotlin_measure(environment, uri),
                               .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        const sxml_host_exi_parse_request parse_request = {
            .input = sxml_kotlin_block_copy(environment, &block, data),
            .document_uri = sxml_kotlin_block_copy(environment, &block, uri),
            .options = sxml_kotlin_exi_options_of(&call, flags)};
        sxml_host_value *result = sxml_host_exi_parse(glue->processor, &parse_request);
        if (!sxml_kotlin_finish(&call, result)) {
            sxml_host_value_release(result);
        }
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, data);
    (*environment)->DeleteLocalRef(environment, uri);
}

/* -------------------------------------------------------------- Schematron */

/* Compiles a Schematron schema, writes its description fields on success,
   and writes the handle or error and side results. */
static void sxml_kotlin_schematron_compile_copied(
    const sxml_kotlin_call *call, sxml_host_schematron *schematron,
    sxml_host_schematron_compile_request *compile_request) {
    JNIEnv *environment = call->environment;
    const uint32_t status = sxml_host_schematron_compile(schematron, compile_request);
    const sxml_host_schematron *handle = status == SXML_STATUS_OK ? schematron : NULL;
    if (handle != NULL && !(*environment)->ExceptionCheck(environment)) {
        sxml_host_schematron_description description;
        memset(&description, 0, sizeof(description));
        sxml_host_schematron_describe(schematron, &description);
        const sxml_kotlin_schematron_compile_fields *fields =
            &call->glue->table.schematron_compile;
        sxml_kotlin_set_bytes(environment,
                              (sxml_kotlin_byte_field){.owner = call->request, .field = fields->title},
                              description.title);
        sxml_kotlin_set_bytes(
            environment,
            (sxml_kotlin_byte_field){.owner = call->request, .field = fields->schema_version},
            description.schema_version);
        sxml_kotlin_set_bytes(
            environment,
            (sxml_kotlin_byte_field){.owner = call->request, .field = fields->schematron_edition},
            description.schematron_edition);
        sxml_kotlin_set_bytes(
            environment,
            (sxml_kotlin_byte_field){.owner = call->request, .field = fields->query_binding},
            description.query_binding);
        sxml_kotlin_set_bytes(
            environment,
            (sxml_kotlin_byte_field){.owner = call->request, .field = fields->effective_phase},
            description.phase);
    }
    const bool is_kept =
        sxml_kotlin_finish_with_side_results(call, handle, compile_request->side_results);
    if (handle == NULL || !is_kept) {
        sxml_host_schematron_destroy(schematron);
    }
}

/* SchematronCompileRequest: creates and compiles an ISO Schematron schema
   (sxml_host_schematron_compile) and writes its metadata and compile
   reports. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_schematronCompile(JNIEnv *environment,
                                                                         jclass owner,
                                                                         jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_schematron_compile_fields *fields = &glue->table.schematron_compile;
    jbyteArray text = (*environment)->GetObjectField(environment, request, fields->text);
    jbyteArray uri = (*environment)->GetObjectField(environment, request, fields->uri);
    jbyteArray base_uri = (*environment)->GetObjectField(environment, request, fields->base_uri);
    jbyteArray phase = (*environment)->GetObjectField(environment, request, fields->phase);
    const sxml_kotlin_text_pairs parameters = sxml_kotlin_pairs_of(&call, fields->parameters);
    _Static_assert(sizeof(sxml_host_schematron_parameter) == 2 * sizeof(sxml_byte_view),
                   "schematron parameter: 2 views");
    const size_t parameter_byte_count =
        parameters.pair_count * sizeof(sxml_host_schematron_parameter);
    sxml_kotlin_block block = {
        .memory = NULL,
        .byte_count = sxml_kotlin_rounded(parameter_byte_count) +
                      sxml_kotlin_measure_pairs(environment, parameters) +
                      sxml_kotlin_measure(environment, text) +
                      sxml_kotlin_measure(environment, uri) +
                      sxml_kotlin_measure(environment, base_uri) +
                      sxml_kotlin_measure(environment, phase),
        .used_byte_count = 0};
    sxml_host_schematron *schematron = sxml_host_schematron_create(glue->processor);
    if (schematron == NULL || !sxml_kotlin_block_allocate(&call, &block)) {
        sxml_host_schematron_destroy(schematron);
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        sxml_host_schematron_parameter *parameter_list =
            sxml_kotlin_block_take(&block, parameter_byte_count);
        sxml_kotlin_copy_pairs(
            environment, parameters,
            (sxml_kotlin_pair_target){.block = &block, .views = (sxml_byte_view *)parameter_list});
        sxml_host_schematron_compile_request compile_request = {
            .text = sxml_kotlin_block_copy(environment, &block, text),
            .uri = sxml_kotlin_block_copy(environment, &block, uri),
            .base_uri = sxml_kotlin_block_copy(environment, &block, base_uri),
            .phase = sxml_kotlin_block_copy(environment, &block, phase),
            .parameters = parameter_list,
            .parameter_count = parameters.pair_count,
            .side_results = {.side_results = NULL, .side_result_count = 0}};
        sxml_kotlin_schematron_compile_copied(&call, schematron, &compile_request);
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, text);
    (*environment)->DeleteLocalRef(environment, uri);
    (*environment)->DeleteLocalRef(environment, base_uri);
    (*environment)->DeleteLocalRef(environment, phase);
    (*environment)->DeleteLocalRef(environment, parameters.texts);
}

/* SchematronValidateRequest: validates a node or XML text against a
   compiled Schematron schema (sxml_host_schematron_validate) and writes
   the JSON result to output. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_schematronValidate(JNIEnv *environment,
                                                                          jclass owner,
                                                                          jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_schematron_validate_fields *fields = &glue->table.schematron_validate;
    jbyteArray text = (*environment)->GetObjectField(environment, request, fields->text);
    jbyteArray document_uri =
        (*environment)->GetObjectField(environment, request, fields->document_uri);
    const uint32_t flags =
        (uint32_t)(*environment)->GetIntField(environment, request, fields->flags);
    sxml_kotlin_block block = {.memory = NULL,
                               .byte_count = sxml_kotlin_measure(environment, text) +
                                             sxml_kotlin_measure(environment, document_uri),
                               .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        const sxml_host_schematron_validate_request validate_request = {
            .node = sxml_kotlin_pointer_of(environment, request, fields->node),
            .text = sxml_kotlin_block_copy(environment, &block, text),
            .document_uri = sxml_kotlin_block_copy(environment, &block, document_uri),
            .reports_fired_rules = (flags & SXML_KOTLIN_SCHEMATRON_FIRED_RULES) != 0 ? 1U : 0U,
            .writes_svrl = (flags & SXML_KOTLIN_SCHEMATRON_SVRL) != 0 ? 1U : 0U};
        sxml_host_schematron *schematron =
            sxml_kotlin_pointer_of(environment, request, fields->schematron);
        if (sxml_host_schematron_validate(schematron, &validate_request) != SXML_STATUS_OK) {
            sxml_kotlin_write_error(&call);
        } else {
            sxml_kotlin_set_bytes(environment,
                                  (sxml_kotlin_byte_field){.owner = request, .field = fields->output},
                                  *sxml_host_output_of(glue->processor));
        }
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, text);
    (*environment)->DeleteLocalRef(environment, document_uri);
}

/* ------------------------------------------- Precompiled programs & disasm */

typedef struct sxml_kotlin_program_stream {
    JNIEnv *environment;
    jobject sink;
    jmethodID write_method;
} sxml_kotlin_program_stream;

static uint32_t sxml_kotlin_program_stream_write(void *state,
                                                 const sxml_host_output_event *event) {
    sxml_kotlin_program_stream *stream = state;
    if (event->output_event_kind != SXML_HOST_OUTPUT_EVENT_KIND_BYTES) {
        return SXML_STATUS_OK;
    }
    jbyteArray chunk = sxml_kotlin_new_bytes(stream->environment, event->bytes);
    if (chunk == NULL) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    (*stream->environment)->CallVoidMethod(stream->environment, stream->sink, stream->write_method,
                                           chunk);
    (*stream->environment)->DeleteLocalRef(stream->environment, chunk);
    if ((*stream->environment)->ExceptionCheck(stream->environment)) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    return SXML_STATUS_OK;
}

static void sxml_kotlin_program_load_variables(const sxml_kotlin_call *call,
                                               const sxml_host_expression *expression) {
    JNIEnv *environment = call->environment;
    sxml_host_expression_description description;
    memset(&description, 0, sizeof(description));
    sxml_host_expression_describe(expression, &description);
    jclass bytes_class = (*environment)->FindClass(environment, SXML_KOTLIN_BYTES);
    if (bytes_class == NULL) {
        return;
    }
    const jsize element_count = (jsize)(description.variable_count * 2U);
    jobjectArray texts =
        (*environment)->NewObjectArray(environment, element_count, bytes_class, NULL);
    (*environment)->DeleteLocalRef(environment, bytes_class);
    for (size_t variable_index = 0; texts != NULL && variable_index < description.variable_count;
         variable_index += 1) {
        const sxml_host_variable *entry = &description.variables[variable_index];
        jbyteArray uri = sxml_kotlin_new_bytes(environment, entry->namespace_uri);
        jbyteArray local = uri == NULL ? NULL : sxml_kotlin_new_bytes(environment, entry->local_name);
        if (local == NULL) {
            (*environment)->DeleteLocalRef(environment, uri);
            break;
        }
        (*environment)->SetObjectArrayElement(environment, texts, (jsize)(variable_index * 2U), uri);
        (*environment)->SetObjectArrayElement(environment, texts, (jsize)(variable_index * 2U + 1U),
                                              local);
        (*environment)->DeleteLocalRef(environment, uri);
        (*environment)->DeleteLocalRef(environment, local);
    }
    if (texts != NULL && !(*environment)->ExceptionCheck(environment)) {
        (*environment)->SetObjectField(environment, call->request,
                                       call->glue->table.program_load.variables, texts);
    }
    (*environment)->DeleteLocalRef(environment, texts);
}

static void sxml_kotlin_program_load_schematron_metadata(const sxml_kotlin_call *call,
                                                         const sxml_host_schematron *schematron) {
    JNIEnv *environment = call->environment;
    sxml_host_schematron_description description;
    memset(&description, 0, sizeof(description));
    sxml_host_schematron_describe(schematron, &description);
    const sxml_kotlin_program_load_fields *fields = &call->glue->table.program_load;
    sxml_kotlin_set_bytes(environment,
                          (sxml_kotlin_byte_field){.owner = call->request, .field = fields->title},
                          description.title);
    sxml_kotlin_set_bytes(
        environment,
        (sxml_kotlin_byte_field){.owner = call->request, .field = fields->schema_version},
        description.schema_version);
    sxml_kotlin_set_bytes(
        environment,
        (sxml_kotlin_byte_field){.owner = call->request, .field = fields->schematron_edition},
        description.schematron_edition);
    sxml_kotlin_set_bytes(
        environment,
        (sxml_kotlin_byte_field){.owner = call->request, .field = fields->query_binding},
        description.query_binding);
    sxml_kotlin_set_bytes(
        environment,
        (sxml_kotlin_byte_field){.owner = call->request, .field = fields->effective_phase},
        description.phase);
}

/* ProgramInspectRequest: validates a .sxmlc header and CRC-32 without a
   processor (sxml_host_program_inspect). */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_programInspect(JNIEnv *environment,
                                                                      jclass owner,
                                                                      jobject request) {
    (void)owner;
    jclass request_class = (*environment)->GetObjectClass(environment, request);
    const jfieldID image_field =
        (*environment)->GetFieldID(environment, request_class, "image", SXML_KOTLIN_BYTES);
    const jfieldID status_field =
        image_field == NULL ? NULL
                            : (*environment)->GetFieldID(environment, request_class, "status", "I");
    const jfieldID language_field =
        status_field == NULL ? NULL
                             : (*environment)->GetFieldID(environment, request_class, "language", "I");
    const jfieldID code_format_field =
        language_field == NULL
            ? NULL
            : (*environment)->GetFieldID(environment, request_class, "codeFormat", "I");
    const jfieldID format_version_field =
        code_format_field == NULL
            ? NULL
            : (*environment)->GetFieldID(environment, request_class, "formatVersion", "I");
    const jfieldID features_mask_field =
        format_version_field == NULL
            ? NULL
            : (*environment)->GetFieldID(environment, request_class, "requiredOptionalFeaturesMask",
                                         "I");
    const jfieldID payload_field =
        features_mask_field == NULL
            ? NULL
            : (*environment)->GetFieldID(environment, request_class, "payloadByteCount", "I");
    const jfieldID native_fp_field =
        payload_field == NULL
            ? NULL
            : (*environment)->GetFieldID(environment, request_class, "nativeTableFingerprint", "J");
    const jfieldID features_fp_field =
        native_fp_field == NULL
            ? NULL
            : (*environment)->GetFieldID(environment, request_class, "featuresFingerprint", "J");
    (*environment)->DeleteLocalRef(environment, request_class);
    if (features_fp_field == NULL) {
        return;
    }
    jbyteArray image = (*environment)->GetObjectField(environment, request, image_field);
    jbyte *raw_bytes = NULL;
    size_t byte_count = 0;
    if (image != NULL) {
        byte_count = (size_t)(*environment)->GetArrayLength(environment, image);
        if (byte_count > 0) {
            raw_bytes = (*environment)->GetByteArrayElements(environment, image, NULL);
            if (raw_bytes == NULL) {
                (*environment)->DeleteLocalRef(environment, image);
                return;
            }
        }
    }
    const sxml_byte_view view = {.bytes = (const uint8_t *)raw_bytes, .byte_count = byte_count};
    sxml_host_program_info info;
    memset(&info, 0, sizeof(info));
    const uint32_t status = sxml_host_program_inspect(&view, &info);
    if (raw_bytes != NULL) {
        (*environment)->ReleaseByteArrayElements(environment, image, raw_bytes, JNI_ABORT);
    }
    (*environment)->DeleteLocalRef(environment, image);
    (*environment)->SetIntField(environment, request, status_field, (jint)status);
    if (status == SXML_STATUS_OK) {
        const uint64_t native_fingerprint =
            ((uint64_t)info.native_table_fingerprint_high << 32U) |
            (uint64_t)info.native_table_fingerprint_low;
        const uint64_t features_fingerprint =
            ((uint64_t)info.features_fingerprint_high << 32U) |
            (uint64_t)info.features_fingerprint_low;
        (*environment)->SetIntField(environment, request, language_field, (jint)info.language);
        (*environment)->SetIntField(environment, request, code_format_field, (jint)info.code_format);
        (*environment)->SetIntField(environment, request, format_version_field,
                                    (jint)info.format_version);
        (*environment)->SetIntField(environment, request, features_mask_field,
                                    (jint)info.required_optional_features_mask);
        (*environment)->SetIntField(environment, request, payload_field,
                                    (jint)info.payload_byte_count);
        (*environment)->SetLongField(environment, request, native_fp_field,
                                     (jlong)native_fingerprint);
        (*environment)->SetLongField(environment, request, features_fp_field,
                                     (jlong)features_fingerprint);
    }
}

/* ProgramLoadRequest: loads a precompiled .sxmlc image for XPath, XQuery,
   XSLT, or Schematron. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_programLoad(JNIEnv *environment,
                                                                   jclass owner, jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_program_load_fields *fields = &glue->table.program_load;
    const jint kind = (*environment)->GetIntField(environment, request, fields->kind);
    jbyteArray image = (*environment)->GetObjectField(environment, request, fields->image);
    sxml_kotlin_block block = {.memory = NULL,
                               .byte_count = sxml_kotlin_measure(environment, image),
                               .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
        (*environment)->DeleteLocalRef(environment, image);
        return;
    }
    const sxml_byte_view image_view = sxml_kotlin_block_copy(environment, &block, image);
    void *loaded = NULL;
    switch ((sxml_kotlin_handle_kind)kind) {
    case SXML_KOTLIN_HANDLE_KIND_EXPRESSION: {
        sxml_host_expression *expression = sxml_host_expression_load(glue->processor, &image_view);
        if (expression != NULL) {
            sxml_kotlin_program_load_variables(&call, expression);
        }
        loaded = expression;
        break;
    }
    case SXML_KOTLIN_HANDLE_KIND_QUERY: {
        sxml_host_query *query = sxml_host_query_load(glue->processor, &image_view);
        if (query != NULL) {
            (*environment)->SetBooleanField(
                environment, request, fields->is_updating,
                sxml_host_query_is_updating(query) != 0 ? JNI_TRUE : JNI_FALSE);
        }
        loaded = query;
        break;
    }
    case SXML_KOTLIN_HANDLE_KIND_STYLESHEET:
        loaded = sxml_host_stylesheet_load(glue->processor, &image_view);
        break;
    case SXML_KOTLIN_HANDLE_KIND_SCHEMATRON: {
        sxml_host_schematron *schematron = sxml_host_schematron_load(glue->processor, &image_view);
        if (schematron != NULL) {
            sxml_kotlin_program_load_schematron_metadata(&call, schematron);
        }
        loaded = schematron;
        break;
    }
    case SXML_KOTLIN_HANDLE_KIND_VALUE:
    case SXML_KOTLIN_HANDLE_KIND_SCHEMA:
        break;
    }
    sxml_host_release(glue->processor, block.memory);
    (*environment)->DeleteLocalRef(environment, image);
    if (loaded == NULL) {
        sxml_kotlin_write_error(&call);
    } else if ((*environment)->ExceptionCheck(environment)) {
        switch ((sxml_kotlin_handle_kind)kind) {
        case SXML_KOTLIN_HANDLE_KIND_EXPRESSION:
            sxml_host_expression_destroy(loaded);
            break;
        case SXML_KOTLIN_HANDLE_KIND_QUERY:
            sxml_host_query_destroy(loaded);
            break;
        case SXML_KOTLIN_HANDLE_KIND_STYLESHEET:
            sxml_host_stylesheet_destroy(loaded);
            break;
        case SXML_KOTLIN_HANDLE_KIND_SCHEMATRON:
            sxml_host_schematron_destroy(loaded);
            break;
        case SXML_KOTLIN_HANDLE_KIND_VALUE:
        case SXML_KOTLIN_HANDLE_KIND_SCHEMA:
            break;
        }
    } else {
        (*environment)->SetLongField(environment, request, glue->table.request.handle,
                                     sxml_kotlin_handle_of(loaded));
    }
}

/* ProgramSaveRequest: serializes a compiled program to .sxmlc (buffered or
   streamed in chunks). */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_programSave(JNIEnv *environment,
                                                                   jclass owner, jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_program_save_fields *fields = &glue->table.program_save;
    const jint kind = (*environment)->GetIntField(environment, request, fields->kind);
    void *target = sxml_kotlin_pointer_of(environment, request, fields->target);
    jobject sink = (*environment)->GetObjectField(environment, request, fields->sink);
    const jint chunk_size = (*environment)->GetIntField(environment, request, fields->chunk_size);
    sxml_kotlin_program_stream stream = {
        .environment = environment, .sink = sink, .write_method = glue->table.program_sink.write};
    if (sink != NULL) {
        const sxml_host_output_configuration configuration = {
            .writer = {.state = &stream, .write = sxml_kotlin_program_stream_write},
            .chunk_byte_count = chunk_size > 0 ? (uint32_t)chunk_size : 0U};
        (void)sxml_host_set_output(glue->processor, &configuration);
    }
    uint32_t status = SXML_STATUS_INVALID_ARGUMENT;
    switch ((sxml_kotlin_handle_kind)kind) {
    case SXML_KOTLIN_HANDLE_KIND_EXPRESSION:
        status = sxml_host_expression_save(target);
        break;
    case SXML_KOTLIN_HANDLE_KIND_QUERY:
        status = sxml_host_query_save(target);
        break;
    case SXML_KOTLIN_HANDLE_KIND_STYLESHEET:
        status = sxml_host_stylesheet_save(target);
        break;
    case SXML_KOTLIN_HANDLE_KIND_SCHEMATRON:
        status = sxml_host_schematron_save(target);
        break;
    case SXML_KOTLIN_HANDLE_KIND_VALUE:
    case SXML_KOTLIN_HANDLE_KIND_SCHEMA:
        break;
    }
    if (sink != NULL) {
        const sxml_host_output_configuration reset = {.writer = {.state = NULL, .write = NULL},
                                                      .chunk_byte_count = 0U};
        (void)sxml_host_set_output(glue->processor, &reset);
        (*environment)->DeleteLocalRef(environment, sink);
        if ((*environment)->ExceptionCheck(environment)) {
            return;
        }
        if (status != SXML_STATUS_OK) {
            sxml_kotlin_write_error(&call);
        }
        return;
    }
    if (status != SXML_STATUS_OK) {
        sxml_kotlin_write_error(&call);
    } else {
        sxml_kotlin_set_bytes(environment,
                              (sxml_kotlin_byte_field){.owner = request, .field = fields->output},
                              *sxml_host_output_of(glue->processor));
    }
}

/* ProgramDisassembleRequest: disassembles a compiled program's bytecode in
   text, JSON, or XML format (buffered or streamed in chunks). */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_programDisassemble(JNIEnv *environment,
                                                                          jclass owner,
                                                                          jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_program_disassemble_fields *fields = &glue->table.program_disassemble;
    const jint kind = (*environment)->GetIntField(environment, request, fields->kind);
    void *target = sxml_kotlin_pointer_of(environment, request, fields->target);
    const sxml_host_disassemble_request disassemble_request = {
        .format = (uint32_t)(*environment)->GetIntField(environment, request, fields->format),
        .omit_source_locations =
            (*environment)->GetBooleanField(environment, request, fields->omit_source_locations) !=
                    JNI_FALSE
                ? 1U
                : 0U,
        .omit_constants =
            (*environment)->GetBooleanField(environment, request, fields->omit_constants) !=
                    JNI_FALSE
                ? 1U
                : 0U,
        .function_index =
            (uint32_t)(*environment)->GetIntField(environment, request, fields->function_index)};
    jobject sink = (*environment)->GetObjectField(environment, request, fields->sink);
    const jint chunk_size = (*environment)->GetIntField(environment, request, fields->chunk_size);
    sxml_kotlin_program_stream stream = {
        .environment = environment, .sink = sink, .write_method = glue->table.program_sink.write};
    if (sink != NULL) {
        const sxml_host_output_configuration configuration = {
            .writer = {.state = &stream, .write = sxml_kotlin_program_stream_write},
            .chunk_byte_count = chunk_size > 0 ? (uint32_t)chunk_size : 0U};
        (void)sxml_host_set_output(glue->processor, &configuration);
    }
    uint32_t status = SXML_STATUS_INVALID_ARGUMENT;
    switch ((sxml_kotlin_handle_kind)kind) {
    case SXML_KOTLIN_HANDLE_KIND_EXPRESSION:
        status = sxml_host_expression_disassemble(target, &disassemble_request);
        break;
    case SXML_KOTLIN_HANDLE_KIND_QUERY:
        status = sxml_host_query_disassemble(target, &disassemble_request);
        break;
    case SXML_KOTLIN_HANDLE_KIND_STYLESHEET:
        status = sxml_host_stylesheet_disassemble(target, &disassemble_request);
        break;
    case SXML_KOTLIN_HANDLE_KIND_SCHEMATRON:
        status = sxml_host_schematron_disassemble(target, &disassemble_request);
        break;
    case SXML_KOTLIN_HANDLE_KIND_VALUE:
    case SXML_KOTLIN_HANDLE_KIND_SCHEMA:
        break;
    }
    if (sink != NULL) {
        const sxml_host_output_configuration reset = {.writer = {.state = NULL, .write = NULL},
                                                      .chunk_byte_count = 0U};
        (void)sxml_host_set_output(glue->processor, &reset);
        (*environment)->DeleteLocalRef(environment, sink);
        if ((*environment)->ExceptionCheck(environment)) {
            return;
        }
        if (status != SXML_STATUS_OK) {
            sxml_kotlin_write_error(&call);
        }
        return;
    }
    if (status != SXML_STATUS_OK) {
        sxml_kotlin_write_error(&call);
    } else {
        sxml_kotlin_set_bytes(environment,
                              (sxml_kotlin_byte_field){.owner = request, .field = fields->output},
                              *sxml_host_output_of(glue->processor));
    }
}

/* ------------------------------------------------------------------ Release */

/* ReleaseRequest: releases a value or destroys an expression, a query, a
   stylesheet, a schema or a Schematron schema. */
JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_release(JNIEnv *environment, jclass owner,
                                                               jobject request) {
    (void)owner;
    const sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_release_fields *fields = &glue->table.release;
    const jint kind = (*environment)->GetIntField(environment, request, fields->kind);
    void *target = sxml_kotlin_pointer_of(environment, request, fields->target);
    switch ((sxml_kotlin_handle_kind)kind) {
    case SXML_KOTLIN_HANDLE_KIND_VALUE:
        sxml_host_value_release(target);
        break;
    case SXML_KOTLIN_HANDLE_KIND_EXPRESSION:
        sxml_host_expression_destroy(target);
        break;
    case SXML_KOTLIN_HANDLE_KIND_QUERY:
        sxml_host_query_destroy(target);
        break;
    case SXML_KOTLIN_HANDLE_KIND_STYLESHEET:
        sxml_host_stylesheet_destroy(target);
        break;
    case SXML_KOTLIN_HANDLE_KIND_SCHEMA:
        sxml_host_schema_destroy(target);
        break;
    case SXML_KOTLIN_HANDLE_KIND_SCHEMATRON:
        sxml_host_schematron_destroy(target);
        break;
    }
}

/* ------------------------------------------------------ Application bundles */

static jbyteArray sxml_kotlin_new_byte_array(JNIEnv *environment, sxml_byte_view view) {
    jbyteArray array = (*environment)->NewByteArray(environment, (jsize)view.byte_count);
    if (array == NULL) {
        return NULL;
    }
    if (view.byte_count > 0U && view.bytes != NULL) {
        (*environment)->SetByteArrayRegion(environment, array, 0, (jsize)view.byte_count,
                                           (const jbyte *)view.bytes);
    }
    return array;
}

typedef struct sxml_kotlin_array_slot {
    jobjectArray array;
    jsize slot;
} sxml_kotlin_array_slot;

static void sxml_kotlin_set_bytes_slot(JNIEnv *environment, sxml_kotlin_array_slot target,
                                       sxml_byte_view view) {
    jbyteArray bytes = sxml_kotlin_new_byte_array(environment, view);
    if (bytes == NULL) {
        return;
    }
    (*environment)->SetObjectArrayElement(environment, target.array, target.slot, bytes);
    (*environment)->DeleteLocalRef(environment, bytes);
}

JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_bundleOpen(JNIEnv *environment,
                                                                  jclass owner, jobject request) {
    (void)owner;
    jclass cls = (*environment)->GetObjectClass(environment, request);
    const jfieldID archive_field = (*environment)->GetFieldID(environment, cls, "archive", SXML_KOTLIN_BYTES);
    const jfieldID inspect_field = (*environment)->GetFieldID(environment, cls, "inspectOnly", "Z");
    const jfieldID max_bytes_field =
        (*environment)->GetFieldID(environment, cls, "maximumUncompressedByteCount", "I");
    const jfieldID handle_field = (*environment)->GetFieldID(environment, cls, "handle", "J");
    const jfieldID status_field = (*environment)->GetFieldID(environment, cls, "status", "I");
    const jfieldID name_field = (*environment)->GetFieldID(environment, cls, "name", SXML_KOTLIN_BYTES);
    const jfieldID base_uri_field =
        (*environment)->GetFieldID(environment, cls, "baseUri", SXML_KOTLIN_BYTES);
    const jfieldID ep_uri_field =
        (*environment)->GetFieldID(environment, cls, "entrypointUri", SXML_KOTLIN_BYTES);
    const jfieldID ep_lang_field =
        (*environment)->GetFieldID(environment, cls, "entrypointLanguage", "I");
    const jfieldID feat_mask_field =
        (*environment)->GetFieldID(environment, cls, "requiredOptionalFeaturesMask", "I");
    const jfieldID fmt_ver_field = (*environment)->GetFieldID(environment, cls, "formatVersion", "I");
    const jfieldID compressed_field = (*environment)->GetFieldID(environment, cls, "isCompressed", "Z");
    const jfieldID paths_field =
        (*environment)->GetFieldID(environment, cls, "entryPaths", "[" SXML_KOTLIN_BYTES);
    const jfieldID uris_field =
        (*environment)->GetFieldID(environment, cls, "entryUris", "[" SXML_KOTLIN_BYTES);
    const jfieldID media_field =
        (*environment)->GetFieldID(environment, cls, "entryMediaTypes", "[" SXML_KOTLIN_BYTES);
    const jfieldID phases_field =
        (*environment)->GetFieldID(environment, cls, "entryPhases", "[" SXML_KOTLIN_BYTES);
    const jfieldID kinds_field = (*environment)->GetFieldID(environment, cls, "entryKinds", "[I");
    const jfieldID encodings_field =
        (*environment)->GetFieldID(environment, cls, "entryEncodings", "[I");
    const jfieldID counts_field =
        (*environment)->GetFieldID(environment, cls, "entryByteCounts", "[I");
    const jfieldID loaded_field =
        (*environment)->GetFieldID(environment, cls, "entryLoaded", "[Z");
    (*environment)->DeleteLocalRef(environment, cls);
    if (loaded_field == NULL) {
        return;
    }

    jbyteArray archive = (*environment)->GetObjectField(environment, request, archive_field);
    jbyte *raw = NULL;
    size_t count = 0;
    if (archive != NULL) {
        count = (size_t)(*environment)->GetArrayLength(environment, archive);
        if (count > 0U) {
            raw = (*environment)->GetByteArrayElements(environment, archive, NULL);
            if (raw == NULL) {
                (*environment)->DeleteLocalRef(environment, archive);
                return;
            }
        }
    }
    const sxml_byte_view view = {.bytes = (const uint8_t *)raw, .byte_count = count};
    const sxml_host_bundle_open_options options = {
        .inspect_only = (*environment)->GetBooleanField(environment, request, inspect_field) != JNI_FALSE
                            ? 1U
                            : 0U,
        .maximum_uncompressed_byte_count =
            (uint32_t)(*environment)->GetIntField(environment, request, max_bytes_field),
    };
    sxml_host_bundle *bundle = NULL;
    const uint32_t status = sxml_host_bundle_open(&view, &options, &bundle);
    if (raw != NULL) {
        (*environment)->ReleaseByteArrayElements(environment, archive, raw, JNI_ABORT);
    }
    (*environment)->DeleteLocalRef(environment, archive);
    (*environment)->SetIntField(environment, request, status_field, (jint)status);
    if (status != SXML_STATUS_OK || bundle == NULL) {
        return;
    }

    sxml_host_bundle_info info;
    memset(&info, 0, sizeof info);
    if (sxml_host_bundle_get_info(bundle, &info) != SXML_STATUS_OK) {
        sxml_host_bundle_destroy(bundle);
        (*environment)->SetIntField(environment, request, status_field,
                                    (jint)SXML_STATUS_MALFORMED_INPUT);
        return;
    }
    (*environment)->SetLongField(environment, request, handle_field, (jlong)(uintptr_t)bundle);
    sxml_kotlin_set_bytes(environment, (sxml_kotlin_byte_field){.owner = request, .field = name_field},
                          info.name);
    sxml_kotlin_set_bytes(environment,
                          (sxml_kotlin_byte_field){.owner = request, .field = base_uri_field},
                          info.base_uri);
    sxml_kotlin_set_bytes(environment,
                          (sxml_kotlin_byte_field){.owner = request, .field = ep_uri_field},
                          info.entrypoint_uri);
    (*environment)->SetIntField(environment, request, ep_lang_field, (jint)info.entrypoint_language);
    (*environment)->SetIntField(environment, request, feat_mask_field,
                                (jint)info.required_optional_features_mask);
    (*environment)->SetIntField(environment, request, fmt_ver_field, (jint)info.format_version);
    (*environment)->SetBooleanField(environment, request, compressed_field,
                                    info.is_compressed != 0U ? JNI_TRUE : JNI_FALSE);

    jclass bytes_cls = (*environment)->FindClass(environment, SXML_KOTLIN_BYTES);
    if (bytes_cls == NULL) {
        return;
    }
    const jsize entry_count = (jsize)info.entry_count;
    jobjectArray paths =
        (*environment)->NewObjectArray(environment, entry_count, bytes_cls, NULL);
    jobjectArray uris = (*environment)->NewObjectArray(environment, entry_count, bytes_cls, NULL);
    jobjectArray media =
        (*environment)->NewObjectArray(environment, entry_count, bytes_cls, NULL);
    jobjectArray phases =
        (*environment)->NewObjectArray(environment, entry_count, bytes_cls, NULL);
    (*environment)->DeleteLocalRef(environment, bytes_cls);
    jintArray kinds = (*environment)->NewIntArray(environment, entry_count);
    jintArray encodings = (*environment)->NewIntArray(environment, entry_count);
    jintArray byte_counts = (*environment)->NewIntArray(environment, entry_count);
    jbooleanArray loaded = (*environment)->NewBooleanArray(environment, entry_count);
    if (paths == NULL || uris == NULL || media == NULL || phases == NULL || kinds == NULL ||
        encodings == NULL || byte_counts == NULL || loaded == NULL) {
        return;
    }
    for (uint32_t index = 0; index < info.entry_count; index += 1U) {
        sxml_host_bundle_entry_info entry;
        memset(&entry, 0, sizeof entry);
        if (sxml_host_bundle_get_entry(bundle, index, &entry) != SXML_STATUS_OK) {
            continue;
        }
        sxml_kotlin_set_bytes_slot(
            environment, (sxml_kotlin_array_slot){.array = paths, .slot = (jsize)index},
            entry.path);
        sxml_kotlin_set_bytes_slot(
            environment, (sxml_kotlin_array_slot){.array = uris, .slot = (jsize)index},
            entry.uri);
        sxml_kotlin_set_bytes_slot(
            environment, (sxml_kotlin_array_slot){.array = media, .slot = (jsize)index},
            entry.media_type);
        sxml_kotlin_set_bytes_slot(
            environment, (sxml_kotlin_array_slot){.array = phases, .slot = (jsize)index},
            entry.phase);
        const jint entry_kind = (jint)entry.kind;
        const jint entry_encoding = (jint)entry.encoding;
        const jint entry_byte_count = (jint)entry.byte_count;
        const jboolean entry_loaded = entry.is_loaded != 0U ? JNI_TRUE : JNI_FALSE;
        (*environment)->SetIntArrayRegion(environment, kinds, (jsize)index, 1, &entry_kind);
        (*environment)->SetIntArrayRegion(environment, encodings, (jsize)index, 1, &entry_encoding);
        (*environment)->SetIntArrayRegion(environment, byte_counts, (jsize)index, 1,
                                          &entry_byte_count);
        (*environment)->SetBooleanArrayRegion(environment, loaded, (jsize)index, 1, &entry_loaded);
    }
    (*environment)->SetObjectField(environment, request, paths_field, paths);
    (*environment)->SetObjectField(environment, request, uris_field, uris);
    (*environment)->SetObjectField(environment, request, media_field, media);
    (*environment)->SetObjectField(environment, request, phases_field, phases);
    (*environment)->SetObjectField(environment, request, kinds_field, kinds);
    (*environment)->SetObjectField(environment, request, encodings_field, encodings);
    (*environment)->SetObjectField(environment, request, counts_field, byte_counts);
    (*environment)->SetObjectField(environment, request, loaded_field, loaded);
    (*environment)->DeleteLocalRef(environment, paths);
    (*environment)->DeleteLocalRef(environment, uris);
    (*environment)->DeleteLocalRef(environment, media);
    (*environment)->DeleteLocalRef(environment, phases);
    (*environment)->DeleteLocalRef(environment, kinds);
    (*environment)->DeleteLocalRef(environment, encodings);
    (*environment)->DeleteLocalRef(environment, byte_counts);
    (*environment)->DeleteLocalRef(environment, loaded);
}

JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_bundleDestroy(JNIEnv *environment,
                                                                     jclass owner, jlong handle) {
    (void)environment;
    (void)owner;
    sxml_host_bundle_destroy((sxml_host_bundle *)(uintptr_t)handle);
}

JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_bundleReadEntry(JNIEnv *environment,
                                                                       jclass owner,
                                                                       jobject request) {
    (void)owner;
    jclass cls = (*environment)->GetObjectClass(environment, request);
    const jfieldID handle_field = (*environment)->GetFieldID(environment, cls, "handle", "J");
    const jfieldID index_field = (*environment)->GetFieldID(environment, cls, "entryIndex", "I");
    const jfieldID status_field = (*environment)->GetFieldID(environment, cls, "status", "I");
    const jfieldID bytes_field =
        (*environment)->GetFieldID(environment, cls, "bytes", SXML_KOTLIN_BYTES);
    (*environment)->DeleteLocalRef(environment, cls);
    if (bytes_field == NULL) {
        return;
    }
    const sxml_host_bundle *bundle =
        (const sxml_host_bundle *)(uintptr_t)(*environment)->GetLongField(environment, request,
                                                                          handle_field);
    const uint32_t entry_index =
        (uint32_t)(*environment)->GetIntField(environment, request, index_field);
    sxml_byte_view view = {0};
    const uint32_t status = sxml_host_bundle_read_entry(bundle, entry_index, &view);
    (*environment)->SetIntField(environment, request, status_field, (jint)status);
    if (status == SXML_STATUS_OK) {
        sxml_kotlin_set_bytes(environment,
                              (sxml_kotlin_byte_field){.owner = request, .field = bytes_field},
                              view);
    }
}

JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_processorMountBundle(JNIEnv *environment,
                                                                            jclass owner,
                                                                            jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    jclass cls = (*environment)->GetObjectClass(environment, request);
    const jfieldID bundle_field = (*environment)->GetFieldID(environment, cls, "bundleHandle", "J");
    const jfieldID status_field = (*environment)->GetFieldID(environment, cls, "status", "I");
    (*environment)->DeleteLocalRef(environment, cls);
    if (status_field == NULL) {
        return;
    }
    const sxml_host_bundle *bundle =
        (const sxml_host_bundle *)(uintptr_t)(*environment)->GetLongField(environment, request,
                                                                          bundle_field);
    const uint32_t status = sxml_host_processor_mount_bundle(glue->processor, bundle);
    (*environment)->SetIntField(environment, request, status_field, (jint)status);
    if (status != SXML_STATUS_OK) {
        const sxml_kotlin_call call = {
            .environment = environment, .glue = glue, .request = request};
        sxml_kotlin_write_error(&call);
    }
}

JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_processorRunBundle(JNIEnv *environment,
                                                                          jclass owner,
                                                                          jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    const sxml_kotlin_call call = {.environment = environment, .glue = glue, .request = request};
    const sxml_kotlin_bundle_run_fields *fields = &glue->table.bundle_run;
    const sxml_host_bundle *bundle = sxml_kotlin_pointer_of(environment, request, fields->bundle);
    const sxml_kotlin_bindings variables = sxml_kotlin_bindings_of(&call, fields->variables);
    jbyteArray entry_uri_array =
        (jbyteArray)(*environment)->GetObjectField(environment, request, fields->entry_uri);
    const size_t entry_uri_length =
        entry_uri_array != NULL ? (size_t)(*environment)->GetArrayLength(environment, entry_uri_array)
                                : 0U;
    sxml_kotlin_block block = {
        .memory = NULL,
        .byte_count =
            sxml_kotlin_measure_bindings(environment, &variables) + entry_uri_length,
        .used_byte_count = 0};
    if (!sxml_kotlin_block_allocate(&call, &block)) {
        sxml_kotlin_write_out_of_memory(environment, request, &glue->table);
    } else {
        const sxml_host_binding_list copied_variables =
            sxml_kotlin_copy_bindings(environment, &variables, &block);
        sxml_byte_view entry_uri_view = {.bytes = NULL, .byte_count = 0U};
        if (entry_uri_length > 0U) {
            uint8_t *destination = block.memory + block.used_byte_count;
            (*environment)->GetByteArrayRegion(environment, entry_uri_array, 0,
                                               (jsize)entry_uri_length, (jbyte *)destination);
            block.used_byte_count += entry_uri_length;
            entry_uri_view =
                (sxml_byte_view){.bytes = destination, .byte_count = entry_uri_length};
        }
        const sxml_host_bundle_run_request run_request = {
            .bundle = bundle,
            .entry_uri = entry_uri_view,
            .context_value = sxml_kotlin_pointer_of(environment, request, fields->context),
            .variables = copied_variables,
        };
        sxml_host_value *result = sxml_host_processor_run_bundle(glue->processor, &run_request);
        if (!sxml_kotlin_finish(&call, result)) {
            sxml_host_value_release(result);
        }
    }
    if (entry_uri_array != NULL) {
        (*environment)->DeleteLocalRef(environment, entry_uri_array);
    }
    sxml_host_release(glue->processor, block.memory);
    sxml_kotlin_bindings_delete(environment, &variables);
}

typedef struct sxml_kotlin_pinned_array {
    jbyteArray object;
    jbyte *elements;
    sxml_byte_view view;
} sxml_kotlin_pinned_array;

static void sxml_kotlin_pin_bytes(JNIEnv *environment, jbyteArray object,
                                  sxml_kotlin_pinned_array *pinned) {
    memset(pinned, 0, sizeof *pinned);
    if (object == NULL) {
        return;
    }
    const size_t byte_count = (size_t)(*environment)->GetArrayLength(environment, object);
    pinned->object = object;
    if (byte_count > 0U) {
        pinned->elements = (*environment)->GetByteArrayElements(environment, object, NULL);
        if (pinned->elements != NULL) {
            pinned->view = (sxml_byte_view){.bytes = (const uint8_t *)pinned->elements,
                                            .byte_count = byte_count};
        }
    }
}

static void sxml_kotlin_unpin_bytes(JNIEnv *environment, sxml_kotlin_pinned_array *pinned) {
    if (pinned->object != NULL) {
        if (pinned->elements != NULL) {
            (*environment)->ReleaseByteArrayElements(environment, pinned->object, pinned->elements,
                                                     JNI_ABORT);
        }
        (*environment)->DeleteLocalRef(environment, pinned->object);
    }
}

JNIEXPORT void JNICALL Java_dev_tinyactors_sxml_Native_bundleWrite(JNIEnv *environment,
                                                                   jclass owner, jobject request) {
    (void)owner;
    sxml_kotlin_processor *glue = sxml_kotlin_glue_of(environment, request);
    if (glue == NULL) {
        return;
    }
    jclass cls = (*environment)->GetObjectClass(environment, request);
    const jfieldID comp_field = (*environment)->GetFieldID(environment, cls, "compression", "I");
    const jfieldID name_field = (*environment)->GetFieldID(environment, cls, "name", SXML_KOTLIN_BYTES);
    const jfieldID base_field =
        (*environment)->GetFieldID(environment, cls, "baseUri", SXML_KOTLIN_BYTES);
    const jfieldID ep_uri_field =
        (*environment)->GetFieldID(environment, cls, "entrypointUri", SXML_KOTLIN_BYTES);
    const jfieldID ep_lang_field =
        (*environment)->GetFieldID(environment, cls, "entrypointLanguage", "I");
    const jfieldID paths_field =
        (*environment)->GetFieldID(environment, cls, "entryPaths", "[" SXML_KOTLIN_BYTES);
    const jfieldID uris_field =
        (*environment)->GetFieldID(environment, cls, "entryUris", "[" SXML_KOTLIN_BYTES);
    const jfieldID media_field =
        (*environment)->GetFieldID(environment, cls, "entryMediaTypes", "[" SXML_KOTLIN_BYTES);
    const jfieldID phases_field =
        (*environment)->GetFieldID(environment, cls, "entryPhases", "[" SXML_KOTLIN_BYTES);
    const jfieldID kinds_field = (*environment)->GetFieldID(environment, cls, "entryKinds", "[I");
    const jfieldID encodings_field =
        (*environment)->GetFieldID(environment, cls, "entryEncodings", "[I");
    const jfieldID contents_field =
        (*environment)->GetFieldID(environment, cls, "entryContents", "[" SXML_KOTLIN_BYTES);
    const jfieldID output_field =
        (*environment)->GetFieldID(environment, cls, "output", SXML_KOTLIN_BYTES);
    (*environment)->DeleteLocalRef(environment, cls);
    if (output_field == NULL) {
        return;
    }

    sxml_kotlin_pinned_array name_pin;
    sxml_kotlin_pinned_array base_pin;
    sxml_kotlin_pinned_array ep_pin;
    sxml_kotlin_pin_bytes(environment, (*environment)->GetObjectField(environment, request, name_field),
                          &name_pin);
    sxml_kotlin_pin_bytes(environment, (*environment)->GetObjectField(environment, request, base_field),
                          &base_pin);
    sxml_kotlin_pin_bytes(environment,
                          (*environment)->GetObjectField(environment, request, ep_uri_field),
                          &ep_pin);

    jobjectArray paths = (*environment)->GetObjectField(environment, request, paths_field);
    jobjectArray uris = (*environment)->GetObjectField(environment, request, uris_field);
    jobjectArray media = (*environment)->GetObjectField(environment, request, media_field);
    jobjectArray phases = (*environment)->GetObjectField(environment, request, phases_field);
    jintArray kinds = (*environment)->GetObjectField(environment, request, kinds_field);
    jintArray encodings = (*environment)->GetObjectField(environment, request, encodings_field);
    jobjectArray contents = (*environment)->GetObjectField(environment, request, contents_field);

    const size_t entry_count =
        paths != NULL ? (size_t)(*environment)->GetArrayLength(environment, paths) : 0U;
    sxml_host_bundle_write_entry *c_entries = NULL;
    sxml_kotlin_pinned_array *entry_pins = NULL;
    jint *kind_elements = NULL;
    jint *encoding_elements = NULL;
    if (entry_count > 0U) {
        c_entries = sxml_host_allocate(glue->processor,
                                       entry_count * sizeof(sxml_host_bundle_write_entry));
        entry_pins = sxml_host_allocate(glue->processor,
                                        entry_count * 5U * sizeof(sxml_kotlin_pinned_array));
        kind_elements = (*environment)->GetIntArrayElements(environment, kinds, NULL);
        encoding_elements = (*environment)->GetIntArrayElements(environment, encodings, NULL);
        if (c_entries != NULL && entry_pins != NULL && kind_elements != NULL &&
            encoding_elements != NULL) {
            for (size_t index = 0; index < entry_count; index += 1U) {
                sxml_kotlin_pinned_array *slot = &entry_pins[index * 5U];
                sxml_kotlin_pin_bytes(
                    environment, (*environment)->GetObjectArrayElement(environment, paths, (jsize)index),
                    &slot[0]);
                sxml_kotlin_pin_bytes(
                    environment, (*environment)->GetObjectArrayElement(environment, uris, (jsize)index),
                    &slot[1]);
                sxml_kotlin_pin_bytes(
                    environment, (*environment)->GetObjectArrayElement(environment, media, (jsize)index),
                    &slot[2]);
                sxml_kotlin_pin_bytes(
                    environment, (*environment)->GetObjectArrayElement(environment, phases, (jsize)index),
                    &slot[3]);
                sxml_kotlin_pin_bytes(
                    environment,
                    (*environment)->GetObjectArrayElement(environment, contents, (jsize)index),
                    &slot[4]);
                c_entries[index] = (sxml_host_bundle_write_entry){
                    .path = slot[0].view,
                    .uri = slot[1].view,
                    .media_type = slot[2].view,
                    .phase = slot[3].view,
                    .kind = (uint32_t)kind_elements[index],
                    .encoding = (uint32_t)encoding_elements[index],
                    .content = slot[4].view,
                };
            }
        }
    }

    const sxml_host_bundle_write_request write_request = {
        .compression = (uint32_t)(*environment)->GetIntField(environment, request, comp_field),
        .name = name_pin.view,
        .base_uri = base_pin.view,
        .entrypoint_uri = ep_pin.view,
        .entrypoint_language =
            (uint32_t)(*environment)->GetIntField(environment, request, ep_lang_field),
        .entries = c_entries,
        .entry_count = entry_count,
    };
    const uint32_t status = sxml_host_bundle_write(glue->processor, &write_request);

    if (entry_pins != NULL) {
        for (size_t index = 0; index < entry_count * 5U; index += 1U) {
            sxml_kotlin_unpin_bytes(environment, &entry_pins[index]);
        }
    }
    if (kind_elements != NULL) {
        (*environment)->ReleaseIntArrayElements(environment, kinds, kind_elements, JNI_ABORT);
    }
    if (encoding_elements != NULL) {
        (*environment)->ReleaseIntArrayElements(environment, encodings, encoding_elements,
                                                JNI_ABORT);
    }
    sxml_host_release(glue->processor, entry_pins);
    sxml_host_release(glue->processor, c_entries);
    if (paths != NULL) {
        (*environment)->DeleteLocalRef(environment, paths);
    }
    if (uris != NULL) {
        (*environment)->DeleteLocalRef(environment, uris);
    }
    if (media != NULL) {
        (*environment)->DeleteLocalRef(environment, media);
    }
    if (phases != NULL) {
        (*environment)->DeleteLocalRef(environment, phases);
    }
    if (kinds != NULL) {
        (*environment)->DeleteLocalRef(environment, kinds);
    }
    if (encodings != NULL) {
        (*environment)->DeleteLocalRef(environment, encodings);
    }
    if (contents != NULL) {
        (*environment)->DeleteLocalRef(environment, contents);
    }
    sxml_kotlin_unpin_bytes(environment, &ep_pin);
    sxml_kotlin_unpin_bytes(environment, &base_pin);
    sxml_kotlin_unpin_bytes(environment, &name_pin);

    if (status != SXML_STATUS_OK) {
        const sxml_kotlin_call call = {
            .environment = environment, .glue = glue, .request = request};
        sxml_kotlin_write_error(&call);
    } else {
        sxml_kotlin_set_bytes(environment,
                              (sxml_kotlin_byte_field){.owner = request, .field = output_field},
                              *sxml_host_output_of(glue->processor));
    }
}
