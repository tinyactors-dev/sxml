/*
 * The resource part of the function library (packet 2.12, D131): the
 * functions that read the evaluation environment (src/processor_internal.h)
 * rather than their arguments. F&O 4.0, section 17.1 "Functions giving
 * access to external information": fn:collection, fn:uri-collection,
 * fn:unparsed-text, fn:unparsed-text-lines, fn:unparsed-text-available,
 * fn:unparsed-binary, fn:environment-variable,
 * fn:available-environment-variables; the text of section 17.4.5
 * fn:json-doc, whose row is the json part's (D143); section 20.1.3
 * fn:default-language. fn:trace and fn:message, which hand their
 * input to the environment's trace sink, are in src/function_library_error.c.
 *
 * Golden file: src/function_library_math.c (rows, comments); rows as in
 * src/function_library_internal.h.
 *
 * sxml never opens a file: every resource comes from the resolver of the
 * evaluation environment, which a dynamic context made by the processor
 * carries. Without one (a unit test's dynamic context) nothing is
 * available, there are no environment variables, the default language is
 * "en".
 */
#include "evaluator_internal.h"
#include "function_library_core_internal.h"
#include "processor_internal.h"
#include "sxml/processor.h"
#include "sxml/string.h"
#include "text_decoding_internal.h"
#include "xml_internal.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ---------------------------------------------------------------- Errors */

static const sxml_static_error text_not_retrieved_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FOUT1170"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The resource cannot be retrieved (F&O 4.0, fn:unparsed-text)"),
};

static const sxml_static_error text_encoding_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FOUT1190"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The encoding is not supported, the bytes do not decode in it, or a "
        "character is not permitted (F&O 4.0, fn:unparsed-text)"),
};

static const sxml_static_error text_undecodable_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FOUT1200"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "No encoding was given and the bytes are not UTF-8 (F&O 4.0, "
        "fn:unparsed-text)"),
};

/* Raises a dynamic error with code_local_name and the resolver's
   description, or the static error's own when there is none. */
typedef struct described_error {
    const sxml_static_error *error;
    sxml_byte_view description;
} described_error;

static sxml_status report_described(const sxml_function_call *call, described_error error) {
    if (error.description.byte_count == 0) {
        return sxml_function_library_report(call, error.error);
    }
    return sxml_item_heap_raise_error(
        call->item_heap,
        &(sxml_error_raise_request){
            .error_status = error.error->error_status,
            .code = {.namespace_uri = SXML_BYTE_VIEW_FROM_LITERAL(SXML_ERROR_NAMESPACE_URI),
                     .local_name = error.error->code_local_name,
                     .namespace_prefix = SXML_BYTE_VIEW_FROM_LITERAL("err")},
            .description = error.description,
            .has_value = false,
            .value = sxml_sequence_empty(),
            .location = {.source_name = {.bytes = NULL, .byte_count = 0},
                         .line_number = 0,
                         .column_number = 0,
                         .byte_offset = 0}},
        call->error_record);
}

/* --------------------------------------------------------------- Options */

/* The options of fn:unparsed-text and its relatives (F&O 4.0, section
   17.1.5), after the option parameter conventions. */
typedef struct text_options {
    sxml_byte_view encoding_name;
    bool normalizes_newlines;
    bool has_fallback;
    /* fn:json-doc: any codepoint JSON allows passes (F&O 4.0, section
       17.4.5), not only XML characters. */
    bool permits_any_character;
    /* The options read (by text_option_definitions), owned; the
       encoding name borrows from them. */
    sxml_option_values option_values;
} text_options;

/* Which function reads a text resource: its options and checks differ. */
typedef enum text_function {
    SXML_TEXT_FUNCTION_UNPARSED_TEXT,
    SXML_TEXT_FUNCTION_UNPARSED_TEXT_LINES,
    SXML_TEXT_FUNCTION_JSON_DOC,
} text_function;

/* The options of fn:unparsed-text and fn:unparsed-text-lines (F&O 4.0,
   sections 17.1.5 and 17.1.6), by position; -lines reads only the first
   two, so normalize-newlines is an unknown option there. */
enum {
    SXML_TEXT_OPTION_ENCODING,
    SXML_TEXT_OPTION_FALLBACK,
    SXML_TEXT_OPTION_NORMALIZE_NEWLINES,
};

static const sxml_option_definition text_option_definitions[] = {
    SXML_FUNCTION_OPTION("encoding", SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE),
    SXML_FUNCTION_OPTION("fallback", SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("normalize-newlines", SXML_TYPE_XS_BOOLEAN,
                         SXML_OCCURRENCE_EXACTLY_ONE),
};

/*
 * Reads $options (argument 1) of fn:unparsed-text and fn:unparsed-text-
 * lines: a string $S is the map {"encoding": $S}; a map is read by the
 * option parameter conventions (F&O 4.0, section 1.7) with the keys
 * encoding, fallback and normalize-newlines (not for -lines, which always
 * normalizes: XPTY0004, as QT4 fn-unparsed-text-lines-40-014 expects)
 * (F&O 4.0, sections 17.1.5 and 17.1.6). fn:json-doc's options are
 * fn:parse-json's. Release options->option_values on every path.
 */
static sxml_status read_text_options(const sxml_function_call *call, text_function function,
                                     text_options *options) {
    const bool is_lines = function == SXML_TEXT_FUNCTION_UNPARSED_TEXT_LINES;
    *options = (text_options){.encoding_name = {.bytes = NULL, .byte_count = 0},
                              .normalizes_newlines = is_lines,
                              .has_fallback = false,
                              .permits_any_character = function == SXML_TEXT_FUNCTION_JSON_DOC};
    if (function == SXML_TEXT_FUNCTION_JSON_DOC) {
        return SXML_STATUS_OK;
    }
    sxml_optional_item argument;
    sxml_status status = sxml_function_library_read_optional_item(call, 1, &argument);
    if (status != SXML_STATUS_OK || !argument.has_item) {
        return status;
    }
    if (sxml_item_get_kind(argument.item) == SXML_ITEM_KIND_ATOMIC) {
        sxml_atomic_datum datum;
        status = sxml_atomic_item_get_datum(argument.item, &datum);
        if (status == SXML_STATUS_OK && datum.datum_kind == SXML_DATUM_KIND_STRING) {
            options->encoding_name = datum.datum_details.string.utf8;
        }
        return status;
    }
    sxml_option_values *values = &options->option_values;
    status = sxml_function_library_read_options(
        call,
        &(sxml_option_request){
            .argument_index = 1,
            .definitions = {text_option_definitions,
                            is_lines ? SXML_TEXT_OPTION_NORMALIZE_NEWLINES
                                     : sizeof(text_option_definitions) /
                                           sizeof(text_option_definitions[0])}},
        values);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_sequence encoding = values->values[SXML_TEXT_OPTION_ENCODING];
    sxml_atomic_datum datum;
    if (sxml_sequence_get_representation(encoding) == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
        sxml_atomic_item_get_datum(encoding.content, &datum) == SXML_STATUS_OK &&
        datum.datum_kind == SXML_DATUM_KIND_STRING) {
        options->encoding_name = datum.datum_details.string.utf8;
    }
    options->has_fallback = sxml_function_library_option_is_true(
        (sxml_option_lookup){.values = values, .option_index = SXML_TEXT_OPTION_FALLBACK});
    if (!is_lines) {
        options->normalizes_newlines = sxml_function_library_option_is_true(
            (sxml_option_lookup){.values = values,
                                 .option_index = SXML_TEXT_OPTION_NORMALIZE_NEWLINES});
    }
    return SXML_STATUS_OK;
}

/* -------------------------------------------------------------- Decoding */

/* Why a text resource gave no string. */
typedef enum text_failure {
    SXML_TEXT_FAILURE_NONE,
    /* FOUT1170: not retrieved. */
    SXML_TEXT_FAILURE_NOT_RETRIEVED,
    /* FOUT1190: unsupported encoding, bytes that do not decode in the
       encoding candidate, a character not permitted. */
    SXML_TEXT_FAILURE_ENCODING,
    /* FOUT1200: no encoding candidate and bytes that are not UTF-8. */
    SXML_TEXT_FAILURE_UNDECODABLE,
} text_failure;

/* The failure a decoding failure is (src/text_decoding_internal.h). */
static text_failure text_failure_of(sxml_text_decoding_failure failure) {
    switch (failure) {
    case SXML_TEXT_DECODING_FAILURE_ENCODING:
        return SXML_TEXT_FAILURE_ENCODING;
    case SXML_TEXT_DECODING_FAILURE_UNDECODABLE:
        return SXML_TEXT_FAILURE_UNDECODABLE;
    case SXML_TEXT_DECODING_FAILURE_NONE:
        break;
    }
    return SXML_TEXT_FAILURE_NONE;
}

/* ---------------------------------------------------------- Text reading */

/* What fn:unparsed-text read: the text, or why not. */
typedef struct text_outcome {
    text_failure failure;
    /* The resolver's description of a failure to retrieve, borrowed until
       the retrieved resource is released; may be empty. */
    sxml_byte_view description;
    /* The decoded text, in item heap memory; release it on every path. */
    sxml_library_text text;
} text_outcome;

/* The dynamic error a failure raises. */
static sxml_status report_text_failure(const sxml_function_call *call,
                                       const text_outcome *outcome) {
    switch (outcome->failure) {
    case SXML_TEXT_FAILURE_NOT_RETRIEVED:
        return report_described(call, (described_error){.error = &text_not_retrieved_error,
                                                        .description = outcome->description});
    case SXML_TEXT_FAILURE_ENCODING:
        return sxml_function_library_report(call, &text_encoding_error);
    case SXML_TEXT_FAILURE_UNDECODABLE:
        return sxml_function_library_report(call, &text_undecodable_error);
    case SXML_TEXT_FAILURE_NONE:
        break;
    }
    return SXML_STATUS_OK;
}

/* A text resource to read and decode. */
typedef struct text_request {
    sxml_byte_view uri_reference;
    const text_options *options;
} text_request;

/* Decodes a retrieved resource: the encoding named outside the content
   (a charset), else the encoding option (F&O 4.0, section 17.1.5). */
static sxml_status decode_retrieved(const sxml_retrieved_resource *retrieved,
                                    const text_options *options, text_outcome *outcome) {
    const sxml_byte_view candidate = retrieved->encoding_name.byte_count > 0
                                         ? retrieved->encoding_name
                                         : options->encoding_name;
    sxml_text_decoding decoding;
    if (!sxml_text_decoding_choose(
            (sxml_text_decoding_choice){.content = retrieved->content, .candidate = candidate},
            &decoding)) {
        outcome->failure = SXML_TEXT_FAILURE_ENCODING;
        return SXML_STATUS_OK;
    }
    sxml_text_decoding_failure failure = SXML_TEXT_DECODING_FAILURE_NONE;
    const sxml_status status =
        sxml_text_decode(&(sxml_text_decoding_request){
                             .content = retrieved->content,
                             .decoding = decoding,
                             .normalizes_newlines = options->normalizes_newlines,
                             .has_fallback = options->has_fallback,
                             .permits_any_character = options->permits_any_character},
                         &outcome->text, &failure);
    outcome->failure = text_failure_of(failure);
    return status;
}

/*
 * Retrieves and decodes request->uri_reference (F&O 4.0, section
 * 17.1.5) into *outcome, whose text the caller releases. A failure the
 * function raises (FOUT1170, FOUT1190, FOUT1200) is in outcome->failure,
 * not the status, so fn:unparsed-text-available can answer false. An
 * unsupported encoding name is FOUT1190 even before retrieval.
 */
static sxml_status read_text(const sxml_function_call *call, const text_request *request,
                             text_outcome *outcome) {
    *outcome = (text_outcome){.failure = SXML_TEXT_FAILURE_NONE,
                              .description = {.bytes = NULL, .byte_count = 0},
                              .text = {.item_heap = call->item_heap,
                                       .bytes = NULL,
                                       .byte_count = 0,
                                       .byte_capacity = 0}};
    if (request->options->encoding_name.byte_count > 0 &&
        sxml_xml_classify_encoding_name(request->options->encoding_name) ==
            SXML_XML_ENCODING_FAMILY_UNSUPPORTED) {
        outcome->failure = SXML_TEXT_FAILURE_ENCODING;
        return SXML_STATUS_OK;
    }
    sxml_processor_document_loader *loader =
        sxml_processor_document_loader_from_dynamic_context(call->dynamic_context);
    if (loader == NULL) {
        outcome->failure = SXML_TEXT_FAILURE_NOT_RETRIEVED;
        return SXML_STATUS_OK;
    }
    sxml_retrieved_resource retrieved;
    sxml_status status = sxml_processor_document_loader_retrieve(
        loader,
        &(sxml_resource_retrieval_request){
            .resource_kind = SXML_RESOURCE_KIND_TEXT,
            .uri_reference = request->uri_reference,
            .base_uri = sxml_dynamic_context_get_static_base_uri(call->dynamic_context),
            .encoding_name = request->options->encoding_name},
        &retrieved);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (retrieved.is_available) {
        status = decode_retrieved(&retrieved, request->options, outcome);
        sxml_processor_document_loader_release(loader, &retrieved);
        return status;
    }
    outcome->failure = SXML_TEXT_FAILURE_NOT_RETRIEVED;
    /* The description is borrowed until release; report it before. */
    outcome->description = retrieved.description;
    status = report_text_failure(call, outcome);
    sxml_processor_document_loader_release(loader, &retrieved);
    outcome->description = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    return status;
}

/* Reads $source and $options and the text; *has_source is false for an
   empty $source. */
typedef struct text_reading {
    bool has_source;
    text_options options;
    text_outcome outcome;
} text_reading;

static void text_reading_release(text_reading *reading) {
    sxml_function_library_release_options(&reading->options.option_values);
    sxml_function_library_text_release(&reading->outcome.text);
}

/*
 * The shared start of fn:unparsed-text, -lines, -available and
 * fn:json-doc: reads the arguments and the resource. An untrusted call
 * raises FODC0016 (XPath 4.0, 2.2.3: no external resources are available
 * to untrusted code); a retrieval failure is raised as FOUT1170 with the
 * resolver's description (the status says so); a decoding failure is
 * left in reading->outcome.failure.
 */
static sxml_status start_text_reading(const sxml_function_call *call, text_function function,
                                      text_reading *reading) {
    memset(reading, 0, sizeof(*reading));
    reading->outcome.text.item_heap = call->item_heap;
    if (call->dynamic_context == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_status status = sxml_dynamic_context_check_trust(call->dynamic_context, call->error_record);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_optional_item source;
    status = sxml_function_library_read_optional_item(call, 0, &source);
    if (status == SXML_STATUS_OK) {
        status = read_text_options(call, function, &reading->options);
    }
    if (status != SXML_STATUS_OK || !source.has_item) {
        return status;
    }
    reading->has_source = true;
    sxml_string uri_reference;
    status = sxml_function_library_read_string_argument(call, 0, &uri_reference);
    if (status == SXML_STATUS_OK) {
        status = read_text(call,
                           &(text_request){.uri_reference = uri_reference.utf8,
                                           .options = &reading->options},
                           &reading->outcome);
    }
    return status;
}

/* fn:unparsed-text($source as xs:string?, $options as (xs:string |
   map(*))? := {}) as xs:string? (F&O 4.0, section 17.1.5). */
static sxml_status call_unparsed_text(const sxml_function_call *call, sxml_sequence *result) {
    text_reading reading;
    sxml_status status = start_text_reading(call, SXML_TEXT_FUNCTION_UNPARSED_TEXT, &reading);
    if (status == SXML_STATUS_OK && reading.has_source) {
        if (reading.outcome.failure != SXML_TEXT_FAILURE_NONE) {
            status = report_text_failure(call, &reading.outcome);
        } else {
            status = sxml_function_library_make_string(
                call->item_heap, sxml_function_library_text_view(&reading.outcome.text),
                result);
        }
    } else if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_empty();
    }
    text_reading_release(&reading);
    return status;
}

/* The lines of text, a line ending at each LF; a last empty line is
   dropped (F&O 4.0, section 17.1.6). */
static sxml_status make_lines(const sxml_function_call *call, sxml_byte_view text,
                              sxml_sequence *result) {
    size_t line_count = 0;
    for (size_t byte_index = 0; byte_index < text.byte_count; byte_index += 1) {
        line_count += text.bytes[byte_index] == '\n' ? 1U : 0U;
    }
    if (text.byte_count > 0 && text.bytes[text.byte_count - 1] != '\n') {
        line_count += 1;
    }
    if (line_count == 0) {
        *result = sxml_sequence_empty();
        return SXML_STATUS_OK;
    }
    const sxml_allocator allocator = sxml_item_heap_as_allocator(call->item_heap);
    size_t byte_count = 0;
    sxml_status status = sxml_size_multiply(line_count, sizeof(sxml_item), &byte_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = byte_count, .alignment = alignof(sxml_item)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_item *lines = memory;
    size_t made_count = 0;
    size_t line_start = 0;
    for (size_t byte_index = 0; status == SXML_STATUS_OK && made_count < line_count;
         byte_index += 1) {
        if (byte_index < text.byte_count && text.bytes[byte_index] != '\n') {
            continue;
        }
        sxml_sequence line = sxml_sequence_empty();
        status = sxml_function_library_make_string(
            call->item_heap,
            (sxml_byte_view){.bytes = text.bytes + line_start,
                             .byte_count = byte_index - line_start},
            &line);
        if (status == SXML_STATUS_OK) {
            lines[made_count] = line.content;
            made_count += 1;
        }
        line_start = byte_index + 1;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_make_vector(
            call->item_heap, (sxml_item_view){.items = lines, .item_count = made_count}, result);
    }
    for (size_t line_index = 0; line_index < made_count; line_index += 1) {
        sxml_item_release(lines[line_index]);
    }
    sxml_allocator_release(allocator, memory);
    return status;
}

/* fn:unparsed-text-lines($source as xs:string?, $options as (xs:string |
   map(*))? := {}) as xs:string* (F&O 4.0, section 17.1.6): the text with
   newlines normalized, split at each line feed. */
static sxml_status call_unparsed_text_lines(const sxml_function_call *call,
                                            sxml_sequence *result) {
    text_reading reading;
    sxml_status status = start_text_reading(call, SXML_TEXT_FUNCTION_UNPARSED_TEXT_LINES, &reading);
    if (status == SXML_STATUS_OK && reading.has_source) {
        if (reading.outcome.failure != SXML_TEXT_FAILURE_NONE) {
            status = report_text_failure(call, &reading.outcome);
        } else {
            status = make_lines(call, sxml_function_library_text_view(&reading.outcome.text),
                                result);
        }
    } else if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_empty();
    }
    text_reading_release(&reading);
    return status;
}

/* fn:unparsed-text-available($source as xs:string?, $options as
   (xs:string | map(*))? := {}) as xs:boolean (F&O 4.0, section 17.1.7):
   whether fn:unparsed-text would return a string; its dynamic errors
   (FOUT1170, FOUT1190, FOUT1200) mean false. */
static sxml_status call_unparsed_text_available(const sxml_function_call *call,
                                                sxml_sequence *result) {
    text_reading reading;
    sxml_status status = start_text_reading(call, SXML_TEXT_FUNCTION_UNPARSED_TEXT, &reading);
    bool is_available = false;
    if (status == SXML_STATUS_OK) {
        is_available = reading.has_source && reading.outcome.failure == SXML_TEXT_FAILURE_NONE;
    } else if (status == SXML_STATUS_DYNAMIC_ERROR) {
        /* FOUT1170 was raised for a resource not retrieved, FODC0016 for
           an untrusted call. */
        status = SXML_STATUS_OK;
    }
    text_reading_release(&reading);
    if (status == SXML_STATUS_OK) {
        *result = sxml_function_library_make_boolean((sxml_boolean_result){.is_true = is_available});
    }
    return status;
}

/* fn:unparsed-binary($source as xs:string?) as xs:base64Binary? (F&O
   4.0, section 17.1.8): the bytes as they are; FOUT1170 when they cannot
   be retrieved. */
static sxml_status call_unparsed_binary(const sxml_function_call *call, sxml_sequence *result) {
    if (call->dynamic_context == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_optional_item source = {.has_item = false};
    sxml_status status = sxml_dynamic_context_check_trust(call->dynamic_context, call->error_record);
    if (status == SXML_STATUS_OK) {
        status = sxml_function_library_read_optional_item(call, 0, &source);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!source.has_item) {
        *result = sxml_sequence_empty();
        return SXML_STATUS_OK;
    }
    sxml_string uri_reference;
    status = sxml_function_library_read_string_argument(call, 0, &uri_reference);
    sxml_processor_document_loader *loader =
        sxml_processor_document_loader_from_dynamic_context(call->dynamic_context);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (loader == NULL) {
        return sxml_function_library_report(call, &text_not_retrieved_error);
    }
    sxml_retrieved_resource retrieved;
    status = sxml_processor_document_loader_retrieve(
        loader,
        &(sxml_resource_retrieval_request){
            .resource_kind = SXML_RESOURCE_KIND_BINARY,
            .uri_reference = uri_reference.utf8,
            .base_uri = sxml_dynamic_context_get_static_base_uri(call->dynamic_context),
            .encoding_name = {.bytes = NULL, .byte_count = 0}},
        &retrieved);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!retrieved.is_available) {
        status = report_described(call, (described_error){.error = &text_not_retrieved_error,
                                                          .description = retrieved.description});
    } else {
        sxml_item binary = {.representation = 0};
        status = sxml_atomic_item_make(
            call->item_heap,
            &(sxml_atomic_item_request){
                .type = sxml_builtin_type_identifier(SXML_TYPE_XS_BASE64_BINARY),
                .datum = {.datum_kind = SXML_DATUM_KIND_BINARY,
                          .datum_details = {.binary = retrieved.content}}},
            &binary);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(binary);
        }
    }
    sxml_processor_document_loader_release(loader, &retrieved);
    return status;
}

/* -------------------------------------------------------------- JSON doc */

/* The text of fn:json-doc's source (F&O 4.0, section 17.4.5:
   fn:unparsed-text($source)), declared in
   src/function_library_core_internal.h. */
sxml_status sxml_function_library_read_json_document(const sxml_function_call *call,
                                                     sxml_sequence *text) {
    *text = sxml_sequence_empty();
    text_reading reading;
    sxml_status status = start_text_reading(call, SXML_TEXT_FUNCTION_JSON_DOC, &reading);
    if (status == SXML_STATUS_OK && reading.has_source &&
        reading.outcome.failure != SXML_TEXT_FAILURE_NONE) {
        status = report_text_failure(call, &reading.outcome);
    } else if (status == SXML_STATUS_OK && reading.has_source) {
        status = sxml_function_library_make_string(
            call->item_heap, sxml_function_library_text_view(&reading.outcome.text), text);
    }
    text_reading_release(&reading);
    return status;
}

/* ----------------------------------------------------------- Collections */

static const sxml_static_error collection_not_available_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FODC0002"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "No collection is available at the URI (F&O 4.0, fn:collection)"),
};

/* The options of fn:collection ($source, $options) and its URI-only
   form (F&O 4.0, 17.1.3 and 17.1.4). Keep the shared options first. */
enum {
    SXML_COLLECTION_STABLE,
    SXML_COLLECTION_FORM,
    SXML_COLLECTION_RECURSIVE,
    SXML_COLLECTION_MATCH,
    SXML_COLLECTION_MATCH_FLAGS,
    SXML_COLLECTION_IGNORE_ERRORS,
    SXML_COLLECTION_EXTENSIONS,
    SXML_COLLECTION_XML,
    SXML_COLLECTION_JSON,
    SXML_COLLECTION_TEXT,
    SXML_COLLECTION_HTML,
    SXML_COLLECTION_CSV,
    SXML_COLLECTION_OPTION_COUNT,
};

/* The URI-only form takes the shared options, the ones before
   ignore-errors. */
enum { SXML_COLLECTION_URI_OPTION_COUNT = SXML_COLLECTION_IGNORE_ERRORS };

static const sxml_option_definition collection_options[] = {
    SXML_FUNCTION_OPTION("stable", SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("form", SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE),
    SXML_FUNCTION_OPTION("recursive", SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("match", SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE),
    SXML_FUNCTION_OPTION("match-flags", SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("ignore-errors", SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("file-extensions", SXML_TYPE_MAP, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("xml-options", SXML_TYPE_MAP, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("json-options", SXML_TYPE_MAP, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("text-options", SXML_TYPE_MAP, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("html-options", SXML_TYPE_MAP, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("csv-options", SXML_TYPE_MAP, SXML_OCCURRENCE_EXACTLY_ONE),
};

typedef struct collection_state {
    sxml_option_values options;
    sxml_processor_document_loader *loader;
    sxml_retrieved_resource retrieved;
    sxml_sequence_builder *builder;
    sxml_item cache_options;
    sxml_evaluation_memo_key cache_key;
    sxml_sequence_iterator uri_iterator;
    size_t member_index;
    sxml_item readers[SXML_COLLECTION_OPTION_COUNT - SXML_COLLECTION_XML + 1];
    sxml_sequence arguments[2];
    bool reads_uris;
    bool is_stable;
    bool matches_uris;
    bool ignores_errors;
} collection_state;

static const uint8_t collection_computation = 0;

static void release_collection_state(void *storage) {
    collection_state *state = storage;
    sxml_function_library_release_options(&state->options);
    sxml_item_release(state->cache_options);
    sxml_item_release(state->cache_key.subject);
    for (size_t index = 0; index < sizeof(state->readers) / sizeof(state->readers[0]); index += 1) {
        sxml_item_release(state->readers[index]);
    }
    sxml_sequence_release(state->arguments[0]);
    sxml_sequence_builder_destroy(state->builder);
    if (state->loader != NULL) {
        sxml_processor_document_loader_release(state->loader, &state->retrieved);
    }
}

/* Uses the native row with its registered signature. The evaluator calls
   it in the collection's lexical context, including the package's schemas. */
typedef struct collection_function {
    sxml_byte_view name;
    size_t arity;
} collection_function;

static sxml_status collection_function_item(const sxml_function_call *call,
                                            collection_function function, sxml_item *item) {
    sxml_function_query query = {.arity = function.arity};
    sxml_status status = sxml_name_pool_intern_name(
        sxml_item_heap_get_name_pool(call->item_heap),
        &(sxml_name_request){.namespace_uri = {.index = SXML_NAMESPACE_FUNCTIONS},
                             .local_name = function.name},
        &query.function_name);
    sxml_function_entry entry = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_function_table_find(call->dynamic_context->function_table, &query, &entry);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (entry.entry_kind != SXML_FUNCTION_ENTRY_KIND_NATIVE) {
        return report_described(call, (described_error){
            .error = &collection_not_available_error,
            .description = SXML_BYTE_VIEW_FROM_LITERAL("No parser is available for a collection member")});
    }
    return sxml_evaluator_make_function_reference(
        call->dynamic_context,
        &(sxml_function_reference_request){.function_reference =
            &(sxml_ir_function_reference){
                .target = {.target_kind = SXML_IR_FUNCTION_TARGET_KIND_NATIVE,
                           .native_function = entry.native_function},
                .signature = entry.signature}},
        item);
}

static sxml_status collection_cache_key(const sxml_function_call *call, collection_state *state,
                                        sxml_byte_view uri) {
    sxml_sequence absolute = sxml_sequence_empty();
    sxml_status status = sxml_function_library_make_string(call->item_heap, uri, &absolute);
    const sxml_sequence subject[] = {
        absolute,
        sxml_sequence_from_item(sxml_atomic_item_from_integer(
            (int64_t)(uintptr_t)sxml_dynamic_context_get_static_context(call->dynamic_context))),
    };
    state->cache_key.computation = &collection_computation;
    state->cache_key.computation_number |= state->reads_uris ? 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_array_make(call->item_heap,
            (sxml_sequence_view){.sequences = subject, .sequence_count = 2}, &state->cache_key.subject);
    }
    sxml_sequence_release(absolute);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_array_make(
        call->item_heap,
        (sxml_sequence_view){.sequences = state->options.values + 1,
                             .sequence_count = SXML_COLLECTION_OPTION_COUNT - 1},
        &state->cache_options);
}

/* A cache hit writes *cached->sequence and sets cached->is_handled. */
static sxml_status collection_find_cached(const sxml_native_step_request *request,
                                          sxml_fast_path_result *cached) {
    const sxml_function_call *call = request->call;
    collection_state *state = request->state;
    sxml_sequence *result = cached->sequence;
    cached->is_handled = false;
    sxml_sequence entries = sxml_sequence_empty();
    if (!state->is_stable ||
        !sxml_dynamic_context_find_memo(call->dynamic_context, &state->cache_key, &entries)) {
        return SXML_STATUS_OK;
    }
    size_t count = 0;
    sxml_status status = sxml_array_get_size(entries.content, &count);
    for (size_t index = 0; status == SXML_STATUS_OK && index < count; index += 1) {
        sxml_sequence entry = sxml_sequence_empty();
        sxml_sequence options = sxml_sequence_empty();
        status = sxml_array_get_member(entries.content, index, &entry);
        if (status == SXML_STATUS_OK) {
            status = sxml_array_get_member(entry.content, 0, &options);
        }
        sxml_options_match match = SXML_OPTIONS_DIFFER;
        if (status == SXML_STATUS_OK) {
            status = sxml_function_library_same_options(
                call, (sxml_item_pair){.first = state->cache_options, .second = options.content},
                &match);
        }
        if (status == SXML_STATUS_OK && match == SXML_OPTIONS_SAME) {
            status = sxml_array_get_member(entry.content, 1, result);
            if (status == SXML_STATUS_OK) {
                sxml_sequence_retain(*result);
                cached->is_handled = true;
            }
            break;
        }
    }
    return status;
}

static sxml_status collection_store(const sxml_function_call *call, collection_state *state,
                                     sxml_sequence result) {
    if (!state->is_stable) {
        return SXML_STATUS_OK;
    }
    const sxml_sequence pair[] = {sxml_sequence_from_item(state->cache_options), result};
    sxml_item entry = {0};
    sxml_status status = sxml_array_make(
        call->item_heap, (sxml_sequence_view){.sequences = pair, .sequence_count = 2}, &entry);
    sxml_item updated = {0};
    if (status == SXML_STATUS_OK) {
        sxml_sequence previous = sxml_sequence_empty();
        const sxml_sequence member = sxml_sequence_from_item(entry);
        if (sxml_dynamic_context_find_memo(call->dynamic_context, &state->cache_key, &previous)) {
            status = sxml_array_append(
                call->item_heap, &(sxml_array_update){.array = previous.content, .member = member},
                &updated);
        } else {
            status = sxml_array_make(call->item_heap,
                (sxml_sequence_view){.sequences = &member, .sequence_count = 1}, &updated);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_dynamic_context_store_memo(
            call->dynamic_context, &(sxml_evaluation_memo_entry){
                .key = state->cache_key, .value = sxml_sequence_from_item(updated)});
    }
    sxml_item_release(updated);
    sxml_item_release(entry);
    return status;
}

static sxml_status collection_finish(const sxml_native_step_request *request, sxml_sequence result,
                                      sxml_native_step *step) {
    const sxml_status status = collection_store(request->call, request->state, result);
    if (status == SXML_STATUS_OK) {
        *step = (sxml_native_step){.step_kind = SXML_NATIVE_STEP_KIND_FINISH, .result = result};
    } else {
        sxml_sequence_release(result);
    }
    return status;
}

typedef enum collection_uri_selection {
    SXML_COLLECTION_URI_REJECTED,
    SXML_COLLECTION_URI_SELECTED,
} collection_uri_selection;

/* fn:matches provides the flags, regex syntax, and compilation cache.
   Validate against the empty URI as well, so empty collections still
   report invalid patterns and flags. */
static sxml_status collection_matches_uri(const sxml_native_step_request *request, sxml_sequence uri,
                                          collection_uri_selection *selection) {
    const sxml_function_call *call = request->call;
    const collection_state *state = request->state;
    *selection = SXML_COLLECTION_URI_SELECTED;
    if (!state->matches_uris) {
        return SXML_STATUS_OK;
    }
    const sxml_sequence arguments[] = {uri, state->options.values[SXML_COLLECTION_MATCH],
                                       state->options.values[SXML_COLLECTION_MATCH_FLAGS]};
    sxml_function_call matcher = *call;
    matcher.arguments = (sxml_sequence_view){.sequences = arguments, .sequence_count = 3};
    sxml_sequence result = sxml_sequence_empty();
    sxml_status status = sxml_function_library_call_matches(&matcher, &result);
    sxml_atomic_datum truth;
    if (status == SXML_STATUS_OK) {
        status = sxml_atomic_item_get_datum(result.content, &truth);
    }
    if (status == SXML_STATUS_OK) {
        *selection = truth.datum_details.boolean ? SXML_COLLECTION_URI_SELECTED : SXML_COLLECTION_URI_REJECTED;
    }
    return status;
}

static sxml_status collection_prepare_options(const sxml_native_step_request *request) {
    const sxml_function_call *call = request->call;
    collection_state *state = request->state;
    sxml_option_definition definitions[SXML_COLLECTION_OPTION_COUNT];
    memcpy(definitions, collection_options, sizeof(definitions));
    sxml_type_identifier extension_type = {0};
    sxml_status status = sxml_type_registry_register_item_type(
        sxml_item_heap_get_type_registry(call->item_heap),
        &(sxml_type_description){.variety = SXML_TYPE_VARIETY_MAP,
            .variety_details.map_type = {
                .key_type = {.index = SXML_TYPE_XS_STRING},
                .value_type = {.item_type = {.index = SXML_TYPE_XS_STRING},
                               .occurrence = SXML_OCCURRENCE_EXACTLY_ONE}}},
        &extension_type);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    definitions[SXML_COLLECTION_EXTENSIONS].option_type.item_type = extension_type;
    status = sxml_function_library_read_options(call, &(sxml_option_request){
        .argument_index = 1, .definitions = {definitions, state->reads_uris
                            ? SXML_COLLECTION_URI_OPTION_COUNT : SXML_COLLECTION_OPTION_COUNT}}, &state->options);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    for (size_t index = SXML_COLLECTION_EXTENSIONS; index < SXML_COLLECTION_OPTION_COUNT; index += 1) {
        sxml_sequence *value = &state->options.values[index];
        size_t count = 0;
        if (state->options.is_present[index] &&
            sxml_map_get_size(value->content, &count) == SXML_STATUS_OK && count == 0) {
            sxml_sequence_release(*value);
            *value = sxml_sequence_empty();
        }
    }
    state->is_stable = !sxml_function_library_option_is_false(
        (sxml_option_lookup){.values = &state->options, .option_index = SXML_COLLECTION_STABLE});
    state->matches_uris = sxml_sequence_get_representation(state->options.values[SXML_COLLECTION_MATCH])
                          != SXML_SEQUENCE_REPRESENTATION_EMPTY;
    if (state->matches_uris) {
        collection_uri_selection selection;
        status = collection_matches_uri(request, sxml_sequence_empty(), &selection);
    } else {
        sxml_sequence_release(state->options.values[SXML_COLLECTION_MATCH_FLAGS]);
        state->options.values[SXML_COLLECTION_MATCH_FLAGS] = sxml_sequence_empty();
    }
    return status;
}

/* The step a collection call takes: is_finished once it wrote the final
   step, with the whole result. */
typedef struct collection_progress {
    sxml_native_step *step;
    bool is_finished;
} collection_progress;

static sxml_status collection_open(const sxml_native_step_request *request, collection_progress *progress) {
    const sxml_function_call *call = request->call;
    collection_state *state = request->state;
    sxml_native_step *step = progress->step;
    bool *finished = &progress->is_finished;
    sxml_status status = collection_prepare_options(request);
    sxml_optional_item source = {.has_item = false};
    if (status == SXML_STATUS_OK) {
        status = sxml_function_library_read_optional_item(call, 0, &source);
    }
    sxml_string uri_reference = {0};
    if (status == SXML_STATUS_OK && source.has_item) {
        status = sxml_function_library_read_string_argument(call, 0, &uri_reference);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_allocator allocator = sxml_item_heap_as_allocator(call->item_heap);
    sxml_uri_resolution resolution = {0};
    if (source.has_item) {
        status = sxml_uri_resolve(
            &(sxml_uri_resolution_request){
                .reference = uri_reference.utf8,
                .base_uri = sxml_dynamic_context_get_static_base_uri(call->dynamic_context),
                .allocator = allocator},
            &resolution);
        if (status == SXML_STATUS_OK && !sxml_uri_has_scheme(resolution.uri)) {
            status = sxml_function_library_report(call, &collection_not_available_error);
        }
    } else {
        state->cache_key.computation_number = 2U;
    }
    if (status == SXML_STATUS_OK && state->is_stable) {
        status = collection_cache_key(call, state, resolution.uri);
    }
    sxml_sequence cached = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        sxml_fast_path_result hit = {.sequence = &cached};
        status = collection_find_cached(request, &hit);
        *finished = hit.is_handled;
    }
    if (status == SXML_STATUS_OK && *finished) {
        *step = (sxml_native_step){.step_kind = SXML_NATIVE_STEP_KIND_FINISH, .result = cached};
    } else if (status == SXML_STATUS_OK) {
        bool needs_members = state->matches_uris && !state->reads_uris;
        for (size_t index = SXML_COLLECTION_EXTENSIONS; index < SXML_COLLECTION_OPTION_COUNT; index += 1) {
            needs_members = needs_members ||
                sxml_sequence_get_representation(state->options.values[index]) !=
                    SXML_SEQUENCE_REPRESENTATION_EMPTY;
        }
        const sxml_option_lookup recursion = {.values = &state->options, .option_index = SXML_COLLECTION_RECURSIVE};
        const sxml_collection_selection selection = {
            .form = sxml_function_library_option_string((sxml_option_lookup){
                .values = &state->options, .option_index = SXML_COLLECTION_FORM}).utf8,
            .recursion = !state->options.is_present[SXML_COLLECTION_RECURSIVE]
                ? SXML_COLLECTION_RECURSION_DEFAULT
                : sxml_function_library_option_is_true(recursion)
                    ? SXML_COLLECTION_RECURSION_RECURSIVE : SXML_COLLECTION_RECURSION_SHALLOW,
            .has_uri_filter = state->matches_uris,
            .requires_member_uris = needs_members,
        };
        status = sxml_processor_document_loader_retrieve(
            state->loader, &(sxml_resource_retrieval_request){
                .resource_kind = state->reads_uris ? SXML_RESOURCE_KIND_URI_COLLECTION : SXML_RESOURCE_KIND_COLLECTION,
                .uri_reference = uri_reference.utf8,
                .base_uri = sxml_dynamic_context_get_static_base_uri(call->dynamic_context),
                .collection_selection = &selection, .is_default_collection = !source.has_item},
            &state->retrieved);
    }
    sxml_allocator_release(allocator, resolution.memory);
    if (status != SXML_STATUS_OK || *finished) {
        return status;
    }
    if (!state->retrieved.is_available) {
        return report_described(call, (described_error){.error = &collection_not_available_error,
            .description = state->retrieved.description});
    }
    const sxml_resource *resource = &state->retrieved.resource;
    if (resource->resource_form == SXML_RESOURCE_FORM_SEQUENCE &&
        (!state->reads_uris || !state->matches_uris)) {
        *finished = true;
        sxml_sequence_retain(resource->items);
        return collection_finish(request, resource->items, step);
    }
    state->uri_iterator = sxml_sequence_iterator_start(resource->items);
    state->ignores_errors = state->options.is_present[SXML_COLLECTION_IGNORE_ERRORS]
        ? sxml_function_library_option_is_true((sxml_option_lookup){
              .values = &state->options, .option_index = SXML_COLLECTION_IGNORE_ERRORS})
        : resource->ignores_collection_member_errors;
    return sxml_sequence_builder_create(
        allocator, &(sxml_sequence_builder_configuration){.item_heap = call->item_heap}, &state->builder);
}

typedef struct collection_format {
    sxml_byte_view extension;
    sxml_byte_view media_type;
    collection_function reader;
    size_t option;
} collection_format;

static const collection_format collection_formats[] = {
    {SXML_BYTE_VIEW_INITIALIZER("xml"), SXML_BYTE_VIEW_INITIALIZER("application/xml"),
     {SXML_BYTE_VIEW_INITIALIZER("doc"), 2}, SXML_COLLECTION_XML},
    {SXML_BYTE_VIEW_INITIALIZER("json"), SXML_BYTE_VIEW_INITIALIZER("application/json"),
     {SXML_BYTE_VIEW_INITIALIZER("json-doc"), 2}, SXML_COLLECTION_JSON},
    {SXML_BYTE_VIEW_INITIALIZER("txt"), SXML_BYTE_VIEW_INITIALIZER("text/plain"),
     {SXML_BYTE_VIEW_INITIALIZER("unparsed-text"), 2}, SXML_COLLECTION_TEXT},
    {SXML_BYTE_VIEW_INITIALIZER("html"), SXML_BYTE_VIEW_INITIALIZER("text/html"),
     {SXML_BYTE_VIEW_INITIALIZER("html-doc"), 2}, SXML_COLLECTION_HTML},
    {SXML_BYTE_VIEW_INITIALIZER("csv"), SXML_BYTE_VIEW_INITIALIZER("text/csv"),
     {SXML_BYTE_VIEW_INITIALIZER("csv-doc"), 2}, SXML_COLLECTION_CSV},
    {SXML_BYTE_VIEW_INITIALIZER(""), SXML_BYTE_VIEW_INITIALIZER("application/octet-stream"),
     {SXML_BYTE_VIEW_INITIALIZER("unparsed-binary"), 1}, SXML_COLLECTION_OPTION_COUNT},
};

static sxml_byte_view collection_extension(sxml_byte_view uri) {
    size_t end = 0;
    size_t after_dot = 0;
    for (; end < uri.byte_count && uri.bytes[end] != '?' && uri.bytes[end] != '#'; end += 1) {
        if (uri.bytes[end] == '/') {
            after_dot = 0;
        } else if (uri.bytes[end] == '.') {
            after_dot = end + 1;
        }
    }
    return after_dot != 0
        ? (sxml_byte_view){.bytes = uri.bytes + after_dot, .byte_count = end - after_dot}
        : (sxml_byte_view){0};
}

static sxml_status collection_media_type(const sxml_native_step_request *request, sxml_byte_view extension,
                                         sxml_byte_view *media_type) {
    const sxml_function_call *call = request->call;
    const collection_state *state = request->state;
    const sxml_sequence extensions = state->options.values[SXML_COLLECTION_EXTENSIONS];
    if (sxml_sequence_get_representation(extensions) == SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        return SXML_STATUS_OK;
    }
    sxml_sequence key = sxml_sequence_empty();
    sxml_status status = sxml_function_library_make_string(call->item_heap, extension, &key);
    sxml_map_lookup lookup = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_map_find(extensions.content, key.content, &lookup);
    }
    sxml_sequence_release(key);
    sxml_atomic_datum datum;
    if (status == SXML_STATUS_OK && lookup.is_found) {
        status = sxml_atomic_item_get_datum(lookup.entry.value.content, &datum);
        if (status == SXML_STATUS_OK) {
            *media_type = datum.datum_details.string.utf8;
        }
    }
    return status;
}

/* Extensions and the media type token are ASCII case-insensitive.
   Media type parameters are separate from the media type itself. */
static bool collection_ascii_equals(sxml_byte_view value, sxml_byte_view lowercase) {
    if (value.byte_count != lowercase.byte_count) {
        return false;
    }
    for (size_t index = 0; index < value.byte_count; index += 1) {
        const uint8_t byte = value.bytes[index];
        const uint8_t folded = byte >= 'A' && byte <= 'Z' ? (uint8_t)(byte + ('a' - 'A')) : byte;
        if (folded != lowercase.bytes[index]) {
            return false;
        }
    }
    return true;
}

static bool collection_has_suffix(sxml_byte_view value, sxml_byte_view suffix) {
    return value.byte_count >= suffix.byte_count && collection_ascii_equals(
        (sxml_byte_view){.bytes = value.bytes + value.byte_count - suffix.byte_count,
                         .byte_count = suffix.byte_count},
        suffix);
}

static const collection_format *collection_format_of(sxml_byte_view media_type,
                                                     sxml_byte_view extension) {
    size_t end = 0;
    while (end < media_type.byte_count && media_type.bytes[end] != ';' &&
           media_type.bytes[end] != ' ' && media_type.bytes[end] != '\t') {
        end += 1;
    }
    media_type.byte_count = end;
    for (size_t index = 0; index < sizeof(collection_formats) / sizeof(collection_formats[0]); index += 1) {
        const collection_format *format = &collection_formats[index];
        if (media_type.byte_count > 0
                ? collection_ascii_equals(media_type, format->media_type)
                : collection_ascii_equals(extension, format->extension)) {
            return format;
        }
    }
    if (collection_ascii_equals(media_type, SXML_BYTE_VIEW_FROM_LITERAL("text/xml")) ||
        collection_has_suffix(media_type, SXML_BYTE_VIEW_FROM_LITERAL("+xml"))) {
        return &collection_formats[0];
    }
    if (collection_has_suffix(media_type, SXML_BYTE_VIEW_FROM_LITERAL("+json"))) {
        return &collection_formats[SXML_COLLECTION_JSON - SXML_COLLECTION_XML];
    }
    if (media_type.byte_count == 0) {
        return &collection_formats[0];
    }
    if (media_type.byte_count >= 5 &&
        collection_ascii_equals((sxml_byte_view){.bytes = media_type.bytes, .byte_count = 5},
                                SXML_BYTE_VIEW_FROM_LITERAL("text/"))) {
        return &collection_formats[SXML_COLLECTION_TEXT - SXML_COLLECTION_XML];
    }
    return &collection_formats[sizeof(collection_formats) / sizeof(collection_formats[0]) - 1];
}

static sxml_status collection_read_member(const sxml_native_step_request *request,
                                          const sxml_collection_member *member,
                                          sxml_native_step *step) {
    const sxml_function_call *call = request->call;
    collection_state *state = request->state;
    const sxml_byte_view extension = collection_extension(member->uri);
    sxml_byte_view media_type = member->media_type;
    sxml_status status = collection_media_type(request, extension, &media_type);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const collection_format *format = collection_format_of(media_type, extension);
    sxml_item *reader = &state->readers[format->option - SXML_COLLECTION_XML];
    if (reader->representation == 0) {
        status = collection_function_item(call, format->reader, reader);
    }
    if (status == SXML_STATUS_OK) {
        state->arguments[1] = format->reader.arity == 2 ? state->options.values[format->option]
                                                        : sxml_sequence_empty();
        *step = (sxml_native_step){.step_kind = SXML_NATIVE_STEP_KIND_CALL,
            .function_item = *reader,
            .arguments = {.sequences = state->arguments, .sequence_count = format->reader.arity},
            .ignores_call_errors = state->ignores_errors};
    }
    return status;
}

/* Each member is selected before it is opened. Parser calls run on the
   evaluator's existing native-step stack, including JSON fallbacks. */
static sxml_status step_collection(const sxml_native_step_request *request,
                                    sxml_native_step *step) {
    collection_state *state = request->state;
    const sxml_function_call *call = request->call;
    /* Set before step 0 by step_item_collection or step_uri_collection. */
    const bool reads_uris = state->reads_uris;
    sxml_status status = SXML_STATUS_OK;
    if (request->step_number == 0) {
        if (call->dynamic_context == NULL) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        status = sxml_dynamic_context_check_trust(call->dynamic_context, call->error_record);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        state->loader = sxml_processor_document_loader_from_dynamic_context(call->dynamic_context);
        if (state->loader == NULL) {
            return sxml_function_library_report(call, &collection_not_available_error);
        }
        collection_progress progress = {.step = step};
        status = collection_open(request, &progress);
        if (status != SXML_STATUS_OK || progress.is_finished) {
            return status;
        }
    } else {
        status = sxml_sequence_builder_append_sequence(state->builder, request->call_result,
                                                        call->error_record);
        sxml_sequence_release(request->call_result);
    }
    const sxml_resource *resource = &state->retrieved.resource;
    while (status == SXML_STATUS_OK) {
        status = sxml_dynamic_context_charge_steps(call->dynamic_context, 1);
        if (status != SXML_STATUS_OK) {
            break;
        }
        sxml_sequence_release(state->arguments[0]);
        state->arguments[0] = sxml_sequence_empty();
        sxml_collection_member member = {0};
        if (resource->resource_form == SXML_RESOURCE_FORM_SEQUENCE) {
            sxml_iteration_step item;
            status = sxml_sequence_iterator_next(&state->uri_iterator, call->error_record, &item);
            if (status != SXML_STATUS_OK || !item.has_item) {
                break;
            }
            state->arguments[0] = sxml_sequence_from_item(item.item);
            sxml_sequence_retain(state->arguments[0]);
        } else {
            if (state->member_index == resource->collection_members.member_count) {
                break;
            }
            member = resource->collection_members.members[state->member_index];
            state->member_index += 1;
            if (!sxml_uri_has_scheme(member.uri)) {
                return SXML_STATUS_INVALID_ARGUMENT;
            }
            sxml_item uri = {0};
            status = sxml_atomic_item_make(
                call->item_heap,
                &(sxml_atomic_item_request){
                    .type = {.index = reads_uris ? SXML_TYPE_XS_ANY_URI : SXML_TYPE_XS_STRING},
                    .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                              .datum_details.string = {.utf8 = member.uri}}},
                &uri);
            if (status == SXML_STATUS_INVALID_UTF8) {
                /* A host file name that cannot be represented as a URI. */
                status = SXML_STATUS_OK;
                continue;
            }
            if (status == SXML_STATUS_OK) {
                state->arguments[0] = sxml_sequence_from_item(uri);
            }
        }
        collection_uri_selection selection = SXML_COLLECTION_URI_REJECTED;
        if (status == SXML_STATUS_OK) {
            status = collection_matches_uri(request, state->arguments[0], &selection);
        }
        if (status == SXML_STATUS_OK && selection == SXML_COLLECTION_URI_SELECTED) {
            if (!reads_uris) {
                return collection_read_member(request, &member, step);
            }
            status = sxml_sequence_builder_append_item(state->builder, state->arguments[0].content);
        }
    }
    sxml_sequence result = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_builder_finish(state->builder, &result);
    }
    return status == SXML_STATUS_OK ? collection_finish(request, result, step) : status;
}

static sxml_status step_item_collection(const sxml_native_step_request *request, sxml_native_step *step) {
    if (request->step_number == 0) {
        collection_state *state = request->state;
        state->reads_uris = false;
    }
    return step_collection(request, step);
}

static sxml_status step_uri_collection(const sxml_native_step_request *request, sxml_native_step *step) {
    if (request->step_number == 0) {
        collection_state *state = request->state;
        state->reads_uris = true;
    }
    return step_collection(request, step);
}

static const sxml_resumable_native_body item_collection_body = {
    .step = step_item_collection,
    .release_state = release_collection_state,
    .state_byte_count = sizeof(collection_state),
    .state_alignment = alignof(collection_state),
};

static const sxml_resumable_native_body uri_collection_body = {
    .step = step_uri_collection,
    .release_state = release_collection_state,
    .state_byte_count = sizeof(collection_state),
    .state_alignment = alignof(collection_state),
};

/* ------------------------------------------------- Environment variables */

/* The environment variables of the evaluation; none without the
   processor's environment. */
static sxml_environment_variable_view environment_variables_of(
    const sxml_function_call *call) {
    const sxml_evaluation_environment *environment =
        sxml_processor_get_evaluation_environment(call->dynamic_context);
    if (environment == NULL) {
        return (sxml_environment_variable_view){.environment_variables = NULL,
                                                .environment_variable_count = 0};
    }
    return environment->environment_variables;
}

/* fn:environment-variable($name as xs:string) as xs:string? (F&O 4.0,
   section 17.1.10): names compared byte for byte, the collation that
   keeps them unique (D104). */
static sxml_status call_environment_variable(const sxml_function_call *call,
                                             sxml_sequence *result) {
    sxml_string name;
    const sxml_status status = sxml_function_library_read_string_argument(call, 0, &name);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_environment_variable_view variables = environment_variables_of(call);
    for (size_t variable_index = 0; variable_index < variables.environment_variable_count;
         variable_index += 1) {
        const sxml_environment_variable *variable =
            &variables.environment_variables[variable_index];
        if (sxml_byte_view_equals(variable->variable_name, name.utf8)) {
            return sxml_function_library_make_string(call->item_heap, variable->variable_value,
                                                     result);
        }
    }
    *result = sxml_sequence_empty();
    return SXML_STATUS_OK;
}

/* fn:available-environment-variables() as xs:string* (F&O 4.0, section
   17.1.11): the names, in the order the host listed them. */
static sxml_status call_available_environment_variables(const sxml_function_call *call,
                                                        sxml_sequence *result) {
    const sxml_environment_variable_view variables = environment_variables_of(call);
    if (variables.environment_variable_count == 0) {
        *result = sxml_sequence_empty();
        return SXML_STATUS_OK;
    }
    const sxml_allocator allocator = sxml_item_heap_as_allocator(call->item_heap);
    size_t byte_count = 0;
    sxml_status status =
        sxml_size_multiply(variables.environment_variable_count, sizeof(sxml_item), &byte_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = byte_count, .alignment = alignof(sxml_item)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_item *names = memory;
    size_t made_count = 0;
    while (status == SXML_STATUS_OK && made_count < variables.environment_variable_count) {
        sxml_sequence name = sxml_sequence_empty();
        status = sxml_function_library_make_string(
            call->item_heap, variables.environment_variables[made_count].variable_name, &name);
        if (status == SXML_STATUS_OK) {
            names[made_count] = name.content;
            made_count += 1;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_make_vector(
            call->item_heap, (sxml_item_view){.items = names, .item_count = made_count}, result);
    }
    for (size_t name_index = 0; name_index < made_count; name_index += 1) {
        sxml_item_release(names[name_index]);
    }
    sxml_allocator_release(allocator, memory);
    return status;
}

/* fn:default-language() as xs:language (F&O 4.0, section 20.1.3): never
   absent; "en" unless the host gives another. */
static sxml_status call_default_language(const sxml_function_call *call,
                                         sxml_sequence *result) {
    const sxml_evaluation_environment *environment =
        sxml_processor_get_evaluation_environment(call->dynamic_context);
    const sxml_byte_view language = environment == NULL ? SXML_BYTE_VIEW_FROM_LITERAL("en")
                                                        : environment->default_language;
    sxml_item item = {.representation = 0};
    const sxml_status status = sxml_atomic_item_make(
        call->item_heap,
        &(sxml_atomic_item_request){
            .type = sxml_builtin_type_identifier(SXML_TYPE_XS_LANGUAGE),
            .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                      .datum_details = {.string = {.utf8 = language}}}},
        &item);
    if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(item);
    }
    return status;
}

/* ------------------------------------------------------------------ Rows */

static const sxml_function_parameter text_parameters[] = {
    SXML_REQUIRED_PARAMETER("source", "xs:string?"),
    SXML_OPTIONAL_PARAMETER("options", "(xs:string | map(*))?")};
static const sxml_function_parameter binary_parameters[] = {
    SXML_REQUIRED_PARAMETER("source", "xs:string?")};
static const sxml_function_parameter collection_parameters[] = {
    SXML_OPTIONAL_PARAMETER("source", "xs:anyURI?"),
    SXML_OPTIONAL_PARAMETER("options", "map(*)?")};
static const sxml_function_parameter environment_variable_parameters[] = {
    SXML_REQUIRED_PARAMETER("name", "xs:string")};

/* Reads the evaluation environment: never evaluated at compile time. */
#define SXML_RESOURCE_PROPERTIES SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT
/* F&O 4.0 classifies these as nondeterministic too (PR 2767). */
#define SXML_NONDETERMINISTIC_RESOURCE_PROPERTIES                                                  \
    (SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT | SXML_NATIVE_FUNCTION_IS_NONDETERMINISTIC)

static const sxml_native_function resource_functions[] = {
    SXML_FUNCTION_ROW("unparsed-text", text_parameters, "xs:string?",
                      SXML_NONDETERMINISTIC_RESOURCE_PROPERTIES, call_unparsed_text),
    SXML_FUNCTION_ROW("unparsed-text-lines", text_parameters, "xs:string*",
                      SXML_NONDETERMINISTIC_RESOURCE_PROPERTIES, call_unparsed_text_lines),
    SXML_FUNCTION_ROW("unparsed-text-available", text_parameters, "xs:boolean",
                      SXML_NONDETERMINISTIC_RESOURCE_PROPERTIES, call_unparsed_text_available),
    SXML_FUNCTION_ROW("unparsed-binary", binary_parameters, "xs:base64Binary?",
                      SXML_NONDETERMINISTIC_RESOURCE_PROPERTIES, call_unparsed_binary),
    {.function_namespace = SXML_NAMESPACE_FUNCTIONS,
     .local_name = SXML_BYTE_VIEW_INITIALIZER("collection"),
     .parameters = {collection_parameters, sizeof(collection_parameters) / sizeof(collection_parameters[0])},
     .result_type = SXML_BYTE_VIEW_INITIALIZER("item()*"),
     .properties = SXML_NONDETERMINISTIC_RESOURCE_PROPERTIES | SXML_NATIVE_FUNCTION_CALLS_FUNCTION_ITEMS,
     .resumable_body = &item_collection_body},
    {.function_namespace = SXML_NAMESPACE_FUNCTIONS,
     .local_name = SXML_BYTE_VIEW_INITIALIZER("uri-collection"),
     .parameters = {collection_parameters, sizeof(collection_parameters) / sizeof(collection_parameters[0])},
     .result_type = SXML_BYTE_VIEW_INITIALIZER("xs:anyURI*"),
     .properties = SXML_NONDETERMINISTIC_RESOURCE_PROPERTIES | SXML_NATIVE_FUNCTION_CALLS_FUNCTION_ITEMS,
     .resumable_body = &uri_collection_body},
    SXML_FUNCTION_ROW("environment-variable", environment_variable_parameters, "xs:string?",
                      SXML_RESOURCE_PROPERTIES, call_environment_variable),
    SXML_NULLARY_FUNCTION_ROW("available-environment-variables", "xs:string*",
                              SXML_RESOURCE_PROPERTIES, call_available_environment_variables),
    SXML_NULLARY_FUNCTION_ROW("default-language", "xs:language", SXML_RESOURCE_PROPERTIES,
                              call_default_language),
};

const sxml_native_function_view sxml_function_library_resource =
    SXML_LIBRARY_PART(resource_functions);
