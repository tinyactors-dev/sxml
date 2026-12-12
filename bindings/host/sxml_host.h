#pragma once

/*
 * The host shim's interface (docs/GLOSSARY.md, "host_shim"; D138, D216,
 * D238): the public API turned into what a garbage-collected or
 * reference-counted host needs. Handles, flat request structs, one error
 * per processor, side results, and serialization into a processor-owned
 * output. The JavaScript package calls it through the export file
 * bindings/javascript/sxml_javascript_exports.c (the "javascript_shim"),
 * the Kotlin binding through its JNI glue, and the Swift package directly
 * through the module map CSxmlHost.
 *
 * Not a public header: it belongs to the bindings, its only callers. Every
 * field of a struct a host touches is one 32-bit word on wasm32 (pointers,
 * sizes, uint32_t; a byte view is two), because the JavaScript package
 * reads and writes them as words. Static assertions in sxml_host.c and
 * sxml_host_full.c check that under __wasm32__; native hosts use the
 * structs as C declares them.
 */
#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "sxml/status.h"
#include "sxml/view.h"
#include "sxml/xdm.h"
#include "sxml/xpath.h"

#include <stddef.h>
#include <stdint.h>

/* The last failure of an operation on a processor, flat for JavaScript. */
typedef struct sxml_host_error {
    uint32_t status;
    sxml_byte_view status_name;
    /* The error code; empty views when the status has no error record. */
    sxml_byte_view code_namespace_uri;
    sxml_byte_view code_local_name;
    sxml_byte_view code_namespace_prefix;
    sxml_byte_view description;
    sxml_byte_view source_name;
    uint32_t line_number;
    uint32_t column_number;
} sxml_host_error;

/* The handles (docs/GLOSSARY.md): opaque to the hosts. */
typedef struct sxml_host_processor sxml_host_processor;

/* A resource request as the host's resolver sees it (include/sxml/
   processor.h, "Resource resolver"). */
typedef struct sxml_host_resource_request {
    /* sxml_resource_kind. */
    uint32_t resource_kind;
    sxml_byte_view uri_reference;
    sxml_byte_view absolute_uri;
    /* The processor that asks, from whose allocator (sxml_host_allocate)
       the answer's bytes come. */
    sxml_host_processor *processor;
} sxml_host_resource_request;

/* The host's answer: form 0 (not available), 1 (bytes in content,
   allocated with sxml_host_allocate on the requesting processor; the shim
   releases them, also when the resolver fails), or, for an XML document,
   SXML_RESOURCE_FORM_BYTE_READER (4): the bytes read a part at a time
   through the processor's byte reader as reader_identifier, a number the
   host chooses (sxml_host_set_byte_reader, D294). */
typedef struct sxml_host_resource {
    uint32_t resource_form;
    sxml_byte_view content;
    uint32_t reader_identifier;
} sxml_host_resource;

/*
 * The host's resolver (D238): a state and a function, the interface every
 * host implements; resolve NULL makes no resource available. resolve
 * writes its answer to resource, which starts as form 0, and returns
 * SXML_STATUS_OK, or another status to stop the call (a host keeps the
 * exception its own resolver threw and rethrows it after the call fails;
 * SXML_STATUS_INPUT_OUTPUT_FAILED is the usual status). It runs during a
 * call on the processor and must not use that processor but for
 * sxml_host_allocate (D71: no call recursion into the same processor).
 */
typedef struct sxml_host_resolver {
    void *state;
    uint32_t (*resolve)(void *state, const sxml_host_resource_request *request,
                        sxml_host_resource *resource);
} sxml_host_resolver;

typedef struct sxml_host_processor_configuration {
    /* That of sxml_counting_allocator_configuration (0 fails none),
       counted from the processor's own first allocation (D23). */
    uint32_t failing_allocation_number;
    /* The features of sxml_host_features the processor may use: bit i
       for the feature at index i; bits past the last are ignored. */
    uint32_t feature_mask;
    sxml_host_resolver resolver;
    /* The host's tree-sitter languages for tree-sitter:parse
       (sxml_processor_configuration.source_code_languages, glossary
       `registered_language`); zero for none. The array, grammars and
       query texts outlive the processor (D288, D293). */
    sxml_source_code_language_view source_code_languages;
    /* sxml_processor_limits.maximum_evaluation_step_count: 0 for sxml's
       default (D295). */
    uint64_t maximum_evaluation_step_count;
    /* sxml_processor_configuration.source_location_policy: 0, AUTOMATIC,
       by default (D313, D318). */
    sxml_source_location_policy source_location_policy;
} sxml_host_processor_configuration;
typedef struct sxml_host_value sxml_host_value;
typedef struct sxml_host_expression sxml_host_expression;

typedef struct sxml_host_parse_request {
    /* The document, in its encoding. */
    sxml_byte_view input;
    /* The document URI and base URI; may be empty. */
    sxml_byte_view document_uri;
} sxml_host_parse_request;

/* A namespace binding as text: prefix (empty for the default element
   namespace) and URI. */
typedef struct sxml_host_namespace {
    sxml_byte_view namespace_prefix;
    sxml_byte_view namespace_uri;
} sxml_host_namespace;

/* An external variable's expanded name. */
typedef struct sxml_host_variable {
    sxml_byte_view namespace_uri;
    sxml_byte_view local_name;
} sxml_host_variable;

typedef struct sxml_host_compile_request {
    sxml_byte_view expression_text;
    sxml_byte_view static_base_uri;
    const sxml_host_namespace *namespaces;
    size_t namespace_count;
    /* Declared with type item()*, in this order; evaluations give one
       value per variable in the same order. */
    const sxml_host_variable *variables;
    size_t variable_count;
} sxml_host_compile_request;

typedef struct sxml_host_evaluate_request {
    /* NULL for an absent focus. */
    const sxml_host_value *context_value;
    /* One per declared variable; NULL leaves it unbound (XPDY0002). */
    const sxml_host_value *const *variable_values;
    size_t variable_value_count;
} sxml_host_evaluate_request;

typedef struct sxml_host_serialize_request {
    const sxml_host_value *value;
    /* The $options of fn:serialize (a map); NULL for the adaptive method
       with its defaults. */
    const sxml_host_value *options;
} sxml_host_serialize_request;

/* --------------------------------------------------------------- Streams */

/*
 * A host may take serialized output a chunk at a time, and give an XML
 * document's bytes a part at a time (D294): the output writer and the byte
 * reader of a processor. Both run during a call on the processor and must
 * not use it (D71); each returns SXML_STATUS_OK, or another status to stop
 * the call (a host keeps the exception it caught and rethrows it after the
 * call fails; SXML_STATUS_INPUT_OUTPUT_FAILED is the usual status).
 */

/* What an output event is (glossary `output_writer`). */
typedef enum sxml_host_output_event_kind {
    /* The next bytes of the current output: the principal output, or the
       result document opened last and not yet closed. */
    SXML_HOST_OUTPUT_EVENT_KIND_BYTES = 0,
    /* A serialized result document begins (XSLT 4.0, 26.2): bytes is its
       absolute URI. */
    SXML_HOST_OUTPUT_EVENT_KIND_RESULT_DOCUMENT_OPENED = 1,
    /* The result document ends; is_abandoned is nonzero when the
       transformation failed while it was open, and the host should then
       discard what it received for it. */
    SXML_HOST_OUTPUT_EVENT_KIND_RESULT_DOCUMENT_CLOSED = 2,
} sxml_host_output_event_kind;

/* One output event; its views are valid during the call. */
typedef struct sxml_host_output_event {
    uint32_t output_event_kind;
    /* BYTES: the bytes, at most the chunk size (glossary `output_chunk`);
       RESULT_DOCUMENT_OPENED: the URI. */
    sxml_byte_view bytes;
    uint32_t is_abandoned;
} sxml_host_output_event;

/* Receives a processor's serializations a chunk at a time. */
typedef struct sxml_host_output_writer {
    void *state;
    uint32_t (*write)(void *state, const sxml_host_output_event *event);
} sxml_host_output_writer;

typedef struct sxml_host_output_configuration {
    /* write NULL: serializations go to the processor's output
       (sxml_host_output_of), as without a configuration. */
    sxml_host_output_writer writer;
    /* The size of a chunk: bytes are gathered in a buffer of this size,
       from the processor's allocator during each serializing call, and
       written when it is full, before a result document opens or closes,
       and at the end; 0 for 65,536. */
    uint32_t chunk_byte_count;
} sxml_host_output_configuration;

/* One read of a byte reader: the reader's identifier and the buffer the
   shim lends; the host writes byte_count (at most the buffer's size, 0
   only at the end) and is_end (nonzero when no bytes follow). */
typedef struct sxml_host_read_request {
    uint32_t reader_identifier;
    sxml_memory_view buffer;
    uint32_t byte_count;
    uint32_t is_end;
} sxml_host_read_request;

/* Reads the documents a resolver delivers as SXML_RESOURCE_FORM_BYTE_READER
   (include/sxml/processor.h, D233): a document XSLT streams is parsed as
   its bytes arrive; fn:doc and the other uses read it whole first. release
   is called once for every reader the resolver delivered, when sxml no
   longer reads it (also before its end, and when the call fails). */
typedef struct sxml_host_byte_reader {
    void *state;
    uint32_t (*read)(void *state, sxml_host_read_request *request);
    void (*release)(void *state, uint32_t reader_identifier);
} sxml_host_byte_reader;

/* ------------------------------------------------- Full module: requests */

/*
 * The structs of the full module's entry points (the section "Full module"
 * below): XQuery, XSLT and XSD, linked into sxml.wasm and the native
 * target sxml_host (every build has every language, D272). Every field is
 * still one 32-bit word on wasm32.
 */

/* An expanded name: an empty local name means none. */
typedef struct sxml_host_name {
    sxml_byte_view namespace_uri;
    sxml_byte_view local_name;
} sxml_host_name;

/* A value bound to a name: an external variable, a stylesheet, template
   or tunnel parameter. */
typedef struct sxml_host_binding {
    sxml_host_name name;
    const sxml_host_value *value;
} sxml_host_binding;

typedef struct sxml_host_binding_list {
    const sxml_host_binding *bindings;
    size_t binding_count;
} sxml_host_binding_list;

/* What a side result is (docs/GLOSSARY.md, "side_result"). */
typedef enum sxml_host_side_result_kind {
    /* A tree an updating query changed: first_value its original root,
       second_value its updated root (include/sxml/xquery.h). */
    SXML_HOST_SIDE_RESULT_KIND_UPDATED_TREE = 0,
    /* A document fn:put stores: uri, first_value the node, second_value
       its serialization parameters or NULL. */
    SXML_HOST_SIDE_RESULT_KIND_PUT_DOCUMENT = 1,
    /* An xsl:result-document: uri, and text (serialized) or first_value
       (a value) as the transformation asked (include/sxml/xslt.h). */
    SXML_HOST_SIDE_RESULT_KIND_RESULT_DOCUMENT = 2,
    /* An xsl:message, failed xsl:assert, fn:message or fn:trace: text as
       the text method writes the value; code and is_terminating for
       xsl:message; uri the source name, with line and column. */
    SXML_HOST_SIDE_RESULT_KIND_MESSAGE = 3,
    /* A schema report (include/sxml/schema.h): code the constraint name,
       text the description, uri the source name, with line and column. */
    SXML_HOST_SIDE_RESULT_KIND_SCHEMA_REPORT = 4,
} sxml_host_side_result_kind;

/*
 * Something a call delivers besides its result, kept by the handle that
 * made it until that handle's next call. Views are the handle's copies.
 * The values are handles (NULL when the kind has none) that the host
 * takes over: it adopts every one after the call, failed or not, and
 * releases it as any other value.
 */
typedef struct sxml_host_side_result {
    uint32_t side_result_kind;
    sxml_byte_view uri;
    sxml_byte_view text;
    sxml_byte_view code;
    sxml_host_value *first_value;
    sxml_host_value *second_value;
    uint32_t line_number;
    uint32_t column_number;
    uint32_t is_terminating;
} sxml_host_side_result;

/* The side results of a call, written by the call into its request. */
typedef struct sxml_host_side_result_list {
    const sxml_host_side_result *side_results;
    size_t side_result_count;
} sxml_host_side_result_list;

typedef struct sxml_host_query sxml_host_query;
typedef struct sxml_host_stylesheet sxml_host_stylesheet;
typedef struct sxml_host_schema sxml_host_schema;

typedef struct sxml_host_query_compile_request {
    /* The main module (XQuery 4.0, 5). */
    sxml_byte_view query_text;
    sxml_byte_view static_base_uri;
    /* Added to XQuery's predeclared prefixes; the prolog may rebind
       them. */
    const sxml_host_namespace *namespaces;
    size_t namespace_count;
} sxml_host_query_compile_request;

typedef struct sxml_host_query_evaluate_request {
    /* NULL for an absent context value. */
    const sxml_host_value *context_value;
    /* The external variables (XQuery 4.0, 5.16); names the query does
       not declare are ignored. */
    sxml_host_binding_list variables;
    /* Nonzero when the host takes documents fn:put stores; zero makes
       fn:put fail with FOUP0002 (include/sxml/xquery.h). */
    uint32_t accepts_put_documents;
    /* Written by the call: updated trees, put documents, messages. */
    sxml_host_side_result_list side_results;
} sxml_host_query_evaluate_request;

typedef struct sxml_host_stylesheet_compile_request {
    /* The principal stylesheet module, an XML document. */
    sxml_byte_view stylesheet_text;
    /* Its base URI (module URI); may be empty. */
    sxml_byte_view static_base_uri;
    /* The static parameters (XSLT 4.0, 9.6). */
    sxml_host_binding_list static_parameters;
} sxml_host_stylesheet_compile_request;

typedef struct sxml_host_transform_request {
    /* The global context item, or NULL (XSLT 4.0, 2.4.2). */
    const sxml_host_value *global_context_item;
    /* APPLY_TEMPLATES: the initial match selection, or NULL for the
       global context item. */
    const sxml_host_value *initial_match_selection;
    sxml_host_binding_list stylesheet_parameters;
    sxml_host_binding_list template_parameters;
    sxml_host_binding_list tunnel_parameters;
    /* CALL_FUNCTION: the arguments, by position. */
    const sxml_host_value *const *function_arguments;
    size_t function_argument_count;
    sxml_byte_view base_output_uri;
    /* The $options of fn:serialize (a map) replacing the parameters of
       the unnamed output definition, method included; NULL keeps them. */
    const sxml_host_value *serialization_options;
    /* Empty local names: the default mode, xsl:initial-template. */
    sxml_host_name initial_mode;
    sxml_host_name initial_template;
    sxml_host_name initial_function;
    /* sxml_xslt_invocation_kind. */
    uint32_t invocation_kind;
    /* sxml_xslt_result_delivery of the principal result; SERIALIZED
       writes it to the processor's output. */
    uint32_t result_delivery;
    /* sxml_xslt_result_delivery of the result documents. */
    uint32_t result_document_delivery;
    /* Nonzero selects the unnamed mode (initial_mode must be empty). */
    uint32_t selects_unnamed_mode;
    /* Written by the call: result documents and messages. */
    sxml_host_side_result_list side_results;
    /* APPLY_TEMPLATES: the absolute URI of a principal source to stream,
       which the resolver is asked for (sxml_xslt_transformation_request.
       streamed_source_uri, D228); empty for none, and then
       initial_match_selection must be NULL (D294). */
    sxml_byte_view streamed_source_uri;
} sxml_host_transform_request;

/* One schema document: its text, or (text.bytes NULL) a URI reference the
   resolver delivers (include/sxml/schema.h, TEXT and RESOLVED). */
typedef struct sxml_host_schema_document {
    sxml_byte_view text;
    /* TEXT: the document's URI; RESOLVED: the reference to resolve. */
    sxml_byte_view uri;
} sxml_host_schema_document;

typedef struct sxml_host_schema_compile_request {
    const sxml_host_schema_document *documents;
    size_t document_count;
    sxml_byte_view base_uri;
    /* Written by the call: every schema report. */
    sxml_host_side_result_list side_results;
} sxml_host_schema_compile_request;

typedef struct sxml_host_validate_request {
    /* A document or element node of the schema's processor, or NULL to
       validate text, an XML document parsed and validated in one pass, so
       that reports have its locations. */
    const sxml_host_value *node;
    sxml_byte_view text;
    /* The text's document URI, and its reports' source name. */
    sxml_byte_view document_uri;
    /* sxml_validation_mode. */
    uint32_t validation_mode;
    /* A type of the schema to validate the root against; an empty local
       name for none. */
    sxml_host_name governing_type;
    /* Written by the call: sxml_validity. */
    uint32_t validity;
    /* Written by the call: every validation report. */
    sxml_host_side_result_list side_results;
} sxml_host_validate_request;

typedef struct sxml_host_schematron sxml_host_schematron;

/* One schema parameter's value (sxml_schematron_parameter). */
typedef struct sxml_host_schematron_parameter {
    sxml_byte_view name;
    sxml_byte_view value;
} sxml_host_schematron_parameter;

typedef struct sxml_host_schematron_compile_request {
    /* The schema's text, or (bytes NULL) a URI reference the resolver
       delivers (include/sxml/schematron.h, TEXT and RESOLVED). */
    sxml_byte_view text;
    sxml_byte_view uri;
    sxml_byte_view base_uri;
    /* A phase id, #ALL, #ANY, or empty for #DEFAULT. */
    sxml_byte_view phase;
    const sxml_host_schematron_parameter *parameters;
    size_t parameter_count;
    /* Written by the call: every compile error, its code with its prefix
       (schematron:syntax, err:XPST0003). */
    sxml_host_side_result_list side_results;
} sxml_host_schematron_compile_request;

/* What sxml_schematron_describe gives; views into the handle. */
typedef struct sxml_host_schematron_description {
    sxml_byte_view title;
    sxml_byte_view schema_version;
    sxml_byte_view schematron_edition;
    sxml_byte_view query_binding;
    sxml_byte_view phase;
} sxml_host_schematron_description;

typedef struct sxml_host_schematron_validate_request {
    /* A node of the schematron's processor, or NULL to validate text,
       parsed with the processor's location policy. */
    const sxml_host_value *node;
    sxml_byte_view text;
    /* The text's document URI, and its locations' source name. */
    sxml_byte_view document_uri;
    /* Nonzero: the fired rules are findings of kind fired-rule too. */
    uint32_t reports_fired_rules;
    /* Nonzero: the result has the SVRL report. */
    uint32_t writes_svrl;
} sxml_host_schematron_validate_request;

/* ------------------------------------------------------------------- EXI */

/*
 * The EXI options of an encode or a parse (include/sxml/exi.h, D333), one
 * word each: sxml_exi_options flattened, with the schema as a handle.
 */
typedef struct sxml_host_exi_options {
    /* sxml_exi_alignment. */
    uint32_t alignment;
    /* Nonzero for each fidelity option (sxml_exi_fidelity). */
    uint32_t preserves_comments;
    uint32_t preserves_processing_instructions;
    uint32_t preserves_dtd;
    uint32_t preserves_prefixes;
    uint32_t preserves_lexical_values;
    uint32_t is_fragment;
    uint32_t is_strict;
    uint32_t allows_self_contained;
    /* Nonzero when the value after it is given. */
    uint32_t has_block_size;
    uint32_t block_size;
    uint32_t has_value_max_length;
    uint32_t value_max_length;
    uint32_t has_value_partition_capacity;
    uint32_t value_partition_capacity;
    /* A compiled schema of the same processor for schema-informed
       grammars, or NULL for the built-in grammars. */
    const sxml_host_schema *schema;
} sxml_host_exi_options;

typedef struct sxml_host_exi_encode_request {
    /* One document or element node. */
    const sxml_host_value *node;
    sxml_host_exi_options options;
    /* Nonzero: the header has the cookie, the options
       (sxml_exi_header_options); the stream is Canonical EXI
       (sxml_exi_canonicalization). */
    uint32_t includes_cookie;
    uint32_t includes_options;
    uint32_t is_canonical;
    /* Nonzero: the header's options name the schemaId; Canonical EXI
       without the options document; Canonical EXI with date-times in UTC. */
    uint32_t includes_schema_identifier;
    uint32_t omits_options_document;
    uint32_t uses_utc_time;
    /* The elements written self-contained (with allows_self_contained),
       each an NCName or Q{uri}local. */
    const sxml_byte_view *self_contained_names;
    uint32_t self_contained_name_count;
} sxml_host_exi_encode_request;

typedef struct sxml_host_exi_parse_request {
    /* The whole stream. */
    sxml_byte_view input;
    /* The document URI and base URI; may be empty. */
    sxml_byte_view document_uri;
    /* The options when the stream's header carries none. */
    sxml_host_exi_options options;
} sxml_host_exi_parse_request;

/* ------------------------------------------------------ Precompiled code */

/* Header metadata of a .sxmlc program container (include/sxml/program.h),
   flattened to 32-bit words on wasm32. */
typedef struct sxml_host_program_info {
    /* sxml_program_language. */
    uint32_t language;
    /* sxml_program_code_format. */
    uint32_t code_format;
    uint32_t format_version;
    uint32_t required_optional_features_mask;
    uint32_t payload_byte_count;
    uint32_t native_table_fingerprint_low;
    uint32_t native_table_fingerprint_high;
    uint32_t features_fingerprint_low;
    uint32_t features_fingerprint_high;
} sxml_host_program_info;

/* Options for disassembling a compiled program into processor output. */
typedef struct sxml_host_disassemble_request {
    /* sxml_program_disassembly_format: 0 text, 1 JSON, 2 XML. */
    uint32_t format;
    /* Nonzero omits source file, line, and column annotations. */
    uint32_t omit_source_locations;
    /* Nonzero omits constant previews and constant table entries. */
    uint32_t omit_constants;
    /* Optional 1-based function index; 0 disassembles every function. */
    uint32_t function_index;
} sxml_host_disassemble_request;

/* Declared external variables of a compiled or loaded XPath expression;
   views borrow from the owning expression and processor name pool. */
typedef struct sxml_host_expression_description {
    const sxml_host_variable *variables;
    size_t variable_count;
} sxml_host_expression_description;

/* ------------------------------------------------------------- Functions */

/*
 * The optional features this link has (include/sxml/processor.h,
 * "Optional features"; D189), as static data. Defined by
 * sxml_host_full_features.c: every feature sxml_all_optional_features()
 * names, in sxml.wasm and the native target sxml_host (D272). At most 32
 * count, so that a feature mask is one word.
 */
sxml_optional_feature_view sxml_host_features(void);

/* The number of the link's features, and the name of the one at
   feature_index (ASCII; NULL and 0 past the last). */
uint32_t sxml_host_feature_count(void);
const uint8_t *sxml_host_feature_name_bytes(uint32_t feature_index);
uint32_t sxml_host_feature_name_byte_count(uint32_t feature_index);

/*
 * Makes a processor (include/sxml/processor.h) as configuration says,
 * whose resource resolver asks configuration->resolver. Returns NULL when
 * out of memory.
 */
sxml_host_processor *sxml_host_processor_create(
    const sxml_host_processor_configuration *configuration);

/* Destroys a processor and returns the allocations of its allocator that
   were still live afterwards: 0 unless something leaked. Every value and
   expression made with it must have been released first (the bindings do
   so). NULL does nothing and returns 0. */
uint32_t sxml_host_processor_destroy(sxml_host_processor *processor);

/* Allocates byte_count bytes (at least 1) from the processor's allocator,
   aligned for any request struct; NULL when out of memory. */
void *sxml_host_allocate(sxml_host_processor *processor, size_t byte_count);

/* Releases memory from sxml_host_allocate; NULL does nothing. */
void sxml_host_release(sxml_host_processor *processor, void *memory);

/* The allocations of the processor's allocator not yet released. */
uint32_t sxml_host_live_allocation_count(const sxml_host_processor *processor);

/* The failure of the processor's last operation; valid until its next. */
const sxml_host_error *sxml_host_error_of(const sxml_host_processor *processor);

/* The bytes of the processor's last serialization; valid until its next
   operation. */
const sxml_byte_view *sxml_host_output_of(const sxml_host_processor *processor);

/* The library version, NUL-terminated ASCII ("0.2.0"). */
const char *sxml_host_version_text(void);

/* Parses an XML document (include/sxml/xml.h) and returns its document
   node as a value, or NULL with the processor's error set. */
sxml_host_value *sxml_host_parse(sxml_host_processor *processor,
                                 const sxml_host_parse_request *request);

/* Makes an xs:string value of text (UTF-8 of XML characters), or returns
   NULL with the processor's error set (SXML_STATUS_INVALID_UTF8,
   SXML_STATUS_INVALID_ARGUMENT for a character XML does not allow: XML
   1.1 Char, as F&O 4.0 reads it, refuses U+0000, U+FFFE and U+FFFF). */
sxml_host_value *sxml_host_string(sxml_host_processor *processor,
                                  const sxml_byte_view *text);

/* Releases a value; NULL does nothing. */
void sxml_host_value_release(sxml_host_value *value);

/* Compiles an XPath 4.0 expression (include/sxml/xpath.h) with the
   namespaces and external variables of request, or returns NULL with the
   processor's error set. */
sxml_host_expression *sxml_host_compile(
    sxml_host_processor *processor, const sxml_host_compile_request *request);

/* Destroys an expression; NULL does nothing. */
void sxml_host_expression_destroy(sxml_host_expression *expression);

/* Evaluates an expression and returns its result as a value, or NULL with
   the processor's error set. request->variable_value_count must be the
   expression's variable count (SXML_STATUS_INVALID_ARGUMENT otherwise). */
sxml_host_value *sxml_host_evaluate(sxml_host_expression *expression,
                                    const sxml_host_evaluate_request *request);

/* Serializes request->value into the processor's output: by the adaptive
   method without options, else as fn:serialize with them (method xml
   unless they name another). Returns the status, with the processor's
   error set on failure. */
uint32_t sxml_host_serialize(sxml_host_processor *processor,
                             const sxml_host_serialize_request *request);

/*
 * Sets where the processor's serializations go until the next call of this
 * function: sxml_host_serialize, sxml_host_query_serialize and, in
 * sxml_host_stylesheet_transform, the serialized principal result and the
 * serialized result documents, which are then written to the writer
 * between their RESULT_DOCUMENT_OPENED and RESULT_DOCUMENT_CLOSED events
 * instead of being side results (D294). The processor's output is then
 * empty after those calls. Returns SXML_STATUS_OK.
 */
uint32_t sxml_host_set_output(sxml_host_processor *processor,
                              const sxml_host_output_configuration *configuration);

/* Sets the processor's byte reader; reader->read NULL (the default) makes a
   resolver's SXML_RESOURCE_FORM_BYTE_READER answer not available. Returns
   SXML_STATUS_OK. */
uint32_t sxml_host_set_byte_reader(sxml_host_processor *processor,
                                   const sxml_host_byte_reader *reader);

/* ----------------------------------------------------------- Full module */

/*
 * In sxml_host_xquery.c, sxml_host_xslt.c and sxml_host_schema.c, linked
 * into sxml.wasm and the native target sxml_host (D272). Each
 * failure returns NULL (or its status) with the processor's error set, as
 * above. A call that writes side results into its request writes them
 * also when it fails.
 */

/* Compiles an XQuery 4.0 main module (include/sxml/xquery.h), with the
   library modules it imports through the resolver. */
sxml_host_query *sxml_host_query_compile(
    sxml_host_processor *processor, const sxml_host_query_compile_request *request);

/* Destroys a query and its side results; NULL does nothing. */
void sxml_host_query_destroy(sxml_host_query *query);

/* 1 when the query's body is an updating expression (XQUF 3.0, 2.2). */
uint32_t sxml_host_query_is_updating(const sxml_host_query *query);

/* Evaluates a query and returns its result (the empty sequence for an
   updating query, whose changes are side results). */
sxml_host_value *sxml_host_query_evaluate(
    sxml_host_query *query, sxml_host_query_evaluate_request *request);

/* Serializes value into the processor's output with the serialization
   parameters the query's output declarations give (XQuery 4.0, 5.22).
   Returns the status. */
uint32_t sxml_host_query_serialize(sxml_host_query *query,
                                   const sxml_host_value *value);

/* Compiles an XSLT 4.0 stylesheet (include/sxml/xslt.h), with the modules
   and packages it uses through the resolver. */
sxml_host_stylesheet *sxml_host_stylesheet_compile(
    sxml_host_processor *processor,
    const sxml_host_stylesheet_compile_request *request);

/* The errors of the processor's last stylesheet compilation, every one
   of them (D320), as SCHEMA_REPORT side results with prefixed codes
   (err:XTSE0010); valid until the next compilation. */
const sxml_host_side_result_list *sxml_host_compile_reports_of(sxml_host_processor *processor);

/* Destroys a stylesheet and its side results; NULL does nothing. */
void sxml_host_stylesheet_destroy(sxml_host_stylesheet *stylesheet);

/* Runs one transformation and returns its principal result as a value
   (the empty sequence when it is serialized to the processor's output). */
sxml_host_value *sxml_host_stylesheet_transform(
    sxml_host_stylesheet *stylesheet, sxml_host_transform_request *request);

/* Makes an empty schema handle, to compile into; NULL when out of
   memory. */
sxml_host_schema *sxml_host_schema_create(sxml_host_processor *processor);

/* Destroys a schema handle and its side results; NULL does nothing. */
void sxml_host_schema_destroy(sxml_host_schema *schema);

/* Compiles the schema documents of request into schema (include/sxml/
   schema.h), every report a side result. Returns the status; a schema
   compiles once (SXML_STATUS_INVALID_ARGUMENT after). */
uint32_t sxml_host_schema_compile(sxml_host_schema *schema,
                                  sxml_host_schema_compile_request *request);

/* Validates request->node (XSD 1.1 Part 1, 5.2) and returns its validated
   copy, or NULL: with the processor's error set when validation failed,
   without it when the node is invalid (request->validity). */
sxml_host_value *sxml_host_schema_validate(sxml_host_schema *schema,
                                           sxml_host_validate_request *request);

/* In sxml_host_exi.c (D333): encodes request->node as an EXI stream into
   the processor's output (or its output writer, as sxml_host_serialize
   writes). Returns the status. */
uint32_t sxml_host_exi_encode(sxml_host_processor *processor,
                              const sxml_host_exi_encode_request *request);

/* Decodes an EXI stream (sxml_processor_parse_exi_document) and returns
   its document node as a value. */
sxml_host_value *sxml_host_exi_parse(sxml_host_processor *processor,
                                     const sxml_host_exi_parse_request *request);

/* In sxml_host_schematron.c (D323): a Schematron handle, made empty and
   compiled once (include/sxml/schematron.h); NULL when out of memory. */
sxml_host_schematron *sxml_host_schematron_create(sxml_host_processor *processor);

/* Destroys a Schematron handle and its side results; NULL does nothing. */
void sxml_host_schematron_destroy(sxml_host_schematron *schematron);

/* Compiles the Schematron schema of request, every compile error a side
   result. Returns the status; a handle compiles once. */
uint32_t sxml_host_schematron_compile(sxml_host_schematron *schematron,
                                      sxml_host_schematron_compile_request *request);

/* Writes the compiled schema's title, schemaVersion, schematronEdition,
   queryBinding and phase (all empty before it compiled). */
void sxml_host_schematron_describe(const sxml_host_schematron *schematron,
                                   sxml_host_schematron_description *description);

/* Validates request's node or text and writes the result, one JSON
   object (see sxml_host_schematron.c), as the processor's output. Returns
   the status: a dynamic error of the rules, text that is not
   well-formed, a limit. */
uint32_t sxml_host_schematron_validate(sxml_host_schematron *schematron,
                                       const sxml_host_schematron_validate_request *request);

/* ------------------------------------------- Precompiled programs & IR */

/* Validates a .sxmlc container image header and CRC-32 checksum without a
   processor and writes its metadata to *info. Returns sxml_status. */
uint32_t sxml_host_program_inspect(const sxml_byte_view *image,
                                   sxml_host_program_info *info);

/* Serializes a compiled XPath expression into a .sxmlc container written to
   the processor's output (or output writer). Returns the status. */
uint32_t sxml_host_expression_save(sxml_host_expression *expression);

/* Loads a precompiled XPath expression from a .sxmlc container image into
   processor, or returns NULL with the processor's error set. */
sxml_host_expression *sxml_host_expression_load(sxml_host_processor *processor,
                                                const sxml_byte_view *image);

/* Writes the declared external variables of expression into *description. */
void sxml_host_expression_describe(const sxml_host_expression *expression,
                                   sxml_host_expression_description *description);

/* Streams a disassembly of expression (text, JSON, or XML) into the
   processor's output (or output writer). Returns the status. */
uint32_t sxml_host_expression_disassemble(sxml_host_expression *expression,
                                          const sxml_host_disassemble_request *request);

/* Serializes a compiled XQuery main module into a .sxmlc container written
   to the processor's output (or output writer). Returns the status. */
uint32_t sxml_host_query_save(sxml_host_query *query);

/* Loads a precompiled XQuery main module from a .sxmlc container image into
   processor, or returns NULL with the processor's error set. */
sxml_host_query *sxml_host_query_load(sxml_host_processor *processor,
                                      const sxml_byte_view *image);

/* Streams a disassembly of query (text, JSON, or XML) into the processor's
   output (or output writer). Returns the status. */
uint32_t sxml_host_query_disassemble(sxml_host_query *query,
                                     const sxml_host_disassemble_request *request);

/* Serializes a compiled XSLT stylesheet into a .sxmlc container written to
   the processor's output (or output writer). Returns the status. */
uint32_t sxml_host_stylesheet_save(sxml_host_stylesheet *stylesheet);

/* Loads a precompiled XSLT stylesheet from a .sxmlc container image into
   processor, or returns NULL with the processor's error set. */
sxml_host_stylesheet *sxml_host_stylesheet_load(sxml_host_processor *processor,
                                                const sxml_byte_view *image);

/* Streams a disassembly of stylesheet (text, JSON, or XML) into the
   processor's output (or output writer). Returns the status. */
uint32_t sxml_host_stylesheet_disassemble(sxml_host_stylesheet *stylesheet,
                                          const sxml_host_disassemble_request *request);

/* Serializes a compiled ISO Schematron schema into a .sxmlc container
   written to the processor's output (or output writer). Returns the status. */
uint32_t sxml_host_schematron_save(sxml_host_schematron *schematron);

/* Loads a precompiled ISO Schematron schema from a .sxmlc container image
   into processor, or returns NULL with the processor's error set. */
sxml_host_schematron *sxml_host_schematron_load(sxml_host_processor *processor,
                                                const sxml_byte_view *image);

/* Streams a disassembly of schematron (text, JSON, or XML) into the
   processor's output (or output writer). Returns the status. */
uint32_t sxml_host_schematron_disassemble(sxml_host_schematron *schematron,
                                          const sxml_host_disassemble_request *request);

/* --------------------------------------------------- Application bundles */

typedef struct sxml_host_bundle sxml_host_bundle;

typedef struct sxml_host_bundle_open_options {
    /* Nonzero reads ONLY fast.xml without inflating or loading payloads. */
    uint32_t inspect_only;
    /* Maximum total uncompressed bytes; 0 uses the library default (256 MiB). */
    uint32_t maximum_uncompressed_byte_count;
} sxml_host_bundle_open_options;

typedef struct sxml_host_bundle_info {
    sxml_byte_view name;
    sxml_byte_view base_uri;
    sxml_byte_view entrypoint_uri;
    uint32_t entrypoint_language;
    uint32_t required_optional_features_mask;
    uint32_t format_version;
    uint32_t entry_count;
    uint32_t is_compressed;
} sxml_host_bundle_info;

typedef struct sxml_host_bundle_entry_info {
    sxml_byte_view path;
    sxml_byte_view uri;
    sxml_byte_view media_type;
    sxml_byte_view phase;
    uint32_t kind;
    uint32_t encoding;
    uint32_t byte_count;
    uint32_t is_loaded;
} sxml_host_bundle_entry_info;

typedef struct sxml_host_bundle_write_entry {
    sxml_byte_view path;
    sxml_byte_view uri;
    sxml_byte_view media_type;
    sxml_byte_view phase;
    uint32_t kind;
    uint32_t encoding;
    sxml_byte_view content;
} sxml_host_bundle_write_entry;

typedef struct sxml_host_bundle_write_request {
    uint32_t compression;
    sxml_byte_view name;
    sxml_byte_view base_uri;
    sxml_byte_view entrypoint_uri;
    uint32_t entrypoint_language;
    const sxml_host_bundle_write_entry *entries;
    size_t entry_count;
} sxml_host_bundle_write_request;

typedef struct sxml_host_bundle_run_request {
    /* Opened bundle to mount for the duration of the call. */
    const sxml_host_bundle *bundle;
    /* Logical URI of the entry to run; empty uses bundle's entrypoint_uri. */
    sxml_byte_view entry_uri;
    /* Optional context value (XPath/XQuery context, XSLT global context and
       initial match selection), or NULL. */
    const sxml_host_value *context_value;
    /* External variables (XPath/XQuery) or stylesheet parameters (XSLT). */
    sxml_host_binding_list variables;
} sxml_host_bundle_run_request;

/* Opens or inspects a `.fast` application bundle into *bundle.
   archive is copied when needed, so the caller may release it after the call.
   Returns sxml_status. */
uint32_t sxml_host_bundle_open(const sxml_byte_view *archive,
                               const sxml_host_bundle_open_options *options,
                               sxml_host_bundle **bundle);

/* Releases bundle and all owned memory. NULL does nothing. */
void sxml_host_bundle_destroy(sxml_host_bundle *bundle);

/* Writes bundle metadata (views borrowed from bundle) into *info. */
uint32_t sxml_host_bundle_get_info(const sxml_host_bundle *bundle,
                                   sxml_host_bundle_info *info);

/* Writes metadata for entry_index (views borrowed from bundle) into *entry. */
uint32_t sxml_host_bundle_get_entry(const sxml_host_bundle *bundle, uint32_t entry_index,
                                    sxml_host_bundle_entry_info *entry);

/* Looks up logical URI in bundle and writes its index to *entry_index. */
uint32_t sxml_host_bundle_find_uri(const sxml_host_bundle *bundle, const sxml_byte_view *uri,
                                   uint32_t *entry_index);

/* Writes the borrowed payload bytes of entry_index into *bytes. */
uint32_t sxml_host_bundle_read_entry(const sxml_host_bundle *bundle, uint32_t entry_index,
                                     sxml_byte_view *bytes);

/* Mounts bundle as processor's primary resource resolver (falling through to
   processor's user resolver), or unmounts when bundle is NULL. bundle must
   outlive being mounted. Returns sxml_status. */
uint32_t sxml_host_processor_mount_bundle(sxml_host_processor *processor,
                                          const sxml_host_bundle *bundle);

/* Temporarily mounts request->bundle (restoring any previously mounted bundle
   resolver on exit), runs its entrypoint (or request->entry_uri) for XPath,
   XQuery, or XSLT entries, and returns the resulting XDM value (or an empty
   sequence when an XSLT transformation produces none), or NULL with the
   processor's error set. */
sxml_host_value *sxml_host_processor_run_bundle(sxml_host_processor *processor,
                                                const sxml_host_bundle_run_request *request);

/* Streams a `.fast` application bundle into processor's output (or
   output writer). Returns sxml_status. */
uint32_t sxml_host_bundle_write(sxml_host_processor *processor,
                                const sxml_host_bundle_write_request *request);
