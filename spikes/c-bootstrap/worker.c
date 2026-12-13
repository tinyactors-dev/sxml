#define _POSIX_C_SOURCE 200809L
#include "sxml/memory.h"
#include "sxml/name.h"
#include "sxml/processor.h"
#include "sxml/string.h"
#include "sxml/xdm.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* What the worker owns to call core: its processor, the output buffer
   modules are serialized into, and the error record of every call. */
typedef struct worker {
    sxml_allocator allocator;
    sxml_processor *processor;
    sxml_output_buffer *output;
    sxml_error_record error;
} worker;

static sxml_byte_view view(const char *text) {
    return (sxml_byte_view){(const unsigned char *)text, strlen(text)};
}

/* The file at path, NUL-terminated and malloc'ed; no bytes when unreadable. */
static sxml_byte_view read_file(const char *path) {
    sxml_byte_view result = {0};
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return result;
    }
    if (fseek(file, 0, SEEK_END) == 0) {
        long size = ftell(file);
        if (size >= 0 && fseek(file, 0, SEEK_SET) == 0) {
            size_t length = (size_t)size;
            unsigned char *data = malloc(length + 1);
            if (data != NULL && fread(data, 1, length, file) == length) {
                data[length] = '\0';
                result = (sxml_byte_view){data, length};
            } else {
                free(data);
            }
        }
    }
    fclose(file);
    return result;
}

static int hex_digit(unsigned char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

/* Reads file: URIs with an absolute path from the file system. */
static sxml_status resolve(void *state, const sxml_resource_request *request,
                           sxml_resource *resource) {
    (void)state;
    sxml_byte_view uri = request->absolute_uri;
    const char prefix[] = "file://";
    if (uri.byte_count <= sizeof(prefix) - 1 ||
        memcmp(uri.bytes, prefix, sizeof(prefix) - 1) != 0 ||
        uri.bytes[sizeof(prefix) - 1] != '/') {
        return SXML_STATUS_OK;
    }
    size_t size = uri.byte_count - (sizeof(prefix) - 1);
    char *path = malloc(size + 1);
    if (path == NULL) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    size_t written = 0;
    for (size_t i = sizeof(prefix) - 1; i < uri.byte_count; ++i) {
        int ch = uri.bytes[i];
        if (ch == '%') {
            int high = i + 2 < uri.byte_count ? hex_digit(uri.bytes[i + 1]) : -1;
            int low = i + 2 < uri.byte_count ? hex_digit(uri.bytes[i + 2]) : -1;
            if (high < 0 || low < 0 || (high == 0 && low == 0)) {
                free(path);
                return SXML_STATUS_INVALID_ARGUMENT;
            }
            ch = high * 16 + low;
            i += 2;
        }
        path[written++] = (char)ch;
    }
    path[written] = '\0';
    resource->content = read_file(path);
    free(path);
    resource->resource_form = resource->content.bytes != NULL
        ? SXML_RESOURCE_FORM_BYTES : SXML_RESOURCE_FORM_NONE;
    return SXML_STATUS_OK;
}

static void release(void *state, const sxml_resource *resource) {
    (void)state;
    free((void *)resource->content.bytes);
}

static const sxml_resource_resolver_operations file_resolver = {.resolve = resolve,
                                                                .release = release};

static void failure(const worker *run, const char *phase) {
    const sxml_byte_view description = run->error.diagnostic.description;
    fprintf(stderr, "%s: %.*s\n", phase, (int)description.byte_count,
            description.byte_count ? (const char *)description.bytes : "");
}

static sxml_xquery_query *query(worker *run, const char *path, const char *base_uri) {
    sxml_byte_view text = read_file(path);
    if (text.bytes == NULL) {
        perror(path);
        return NULL;
    }
    sxml_xquery_query *compiled = NULL;
    const sxml_status status = sxml_xquery_query_create(
        run->allocator,
        &(sxml_xquery_query_configuration){.processor = run->processor,
                                           .expression_text = text,
                                           .static_context = {.static_base_uri = view(base_uri)},
                                           .error_record = &run->error},
        &compiled);
    free((void *)text.bytes);
    return status == SXML_STATUS_OK ? compiled : NULL;
}

/* The result of compiled with bindings, owned; the empty sequence and
   *ok false on failure. */
static sxml_sequence evaluate(worker *run, const sxml_xquery_query *compiled,
                              sxml_variable_binding *bindings, size_t count, int *ok) {
    sxml_sequence result = sxml_sequence_empty();
    *ok = sxml_xquery_query_evaluate(
              compiled,
              &(sxml_xquery_evaluation_request){
                  .dynamic_context = {.variable_bindings = {.variable_bindings = bindings,
                                                            .variable_binding_count = count}},
                  .error_record = &run->error},
              &result) == SXML_STATUS_OK;
    return result;
}

/* An xs:string item holding text, owned; *ok false on failure. */
static sxml_sequence string_value(worker *run, sxml_byte_view text, int *ok) {
    sxml_string string;
    sxml_item item;
    *ok = sxml_string_from_utf8(text, &string) == SXML_STATUS_OK &&
          sxml_atomic_item_make(
              sxml_processor_get_item_heap(run->processor),
              &(sxml_atomic_item_request){
                  .type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
                  .datum = {.datum_kind = SXML_DATUM_KIND_STRING, .datum_details.string = string}},
              &item) == SXML_STATUS_OK;
    return *ok ? sxml_sequence_from_item(item) : sxml_sequence_empty();
}

static sxml_name_identifier name(worker *run, const char *namespace_uri, const char *local_name) {
    sxml_name_pool *names = sxml_processor_get_name_pool(run->processor);
    sxml_name_request request = {.local_name = view(local_name)};
    sxml_name_identifier identifier = {0};
    if ((namespace_uri != NULL &&
         sxml_name_pool_intern_namespace_uri(names, view(namespace_uri), &request.namespace_uri) !=
             SXML_STATUS_OK) ||
        sxml_name_pool_intern_name(names, &request, &identifier) != SXML_STATUS_OK) {
        fputs("intern a variable name: out of memory\n", stderr);
        exit(1);
    }
    return identifier;
}

/* Writes the module serialized by sheet, preceded by its byte count, or
   0 when there is none; releases module. */
static int send_module(worker *run, const sxml_xslt_stylesheet *sheet, sxml_sequence module,
                       int has_module) {
    sxml_output_buffer_clear(run->output);
    sxml_sequence result = sxml_sequence_empty();
    int ok = has_module &&
             sxml_xslt_stylesheet_transform(
                 sheet,
                 &(sxml_xslt_transformation_request){
                     .initial_match_selection = module,
                     .has_initial_match_selection = true,
                     .selects_unnamed_mode = true,
                     .invocation_kind = SXML_XSLT_INVOCATION_KIND_APPLY_TEMPLATES,
                     .result_delivery = SXML_XSLT_RESULT_DELIVERY_SERIALIZED,
                     .output_stream = sxml_output_buffer_as_output_stream(run->output),
                     .error_record = &run->error},
                 &result) == SXML_STATUS_OK;
    if (ok) {
        const sxml_byte_view output = sxml_output_buffer_get_bytes(run->output);
        ok = printf("%zu\n", output.byte_count) >= 0 &&
            fwrite(output.bytes, 1, output.byte_count, stdout) == output.byte_count;
    } else {
        failure(run, "emit module");
        puts("0");
    }
    ok = fflush(stdout) == 0 && ok;
    sxml_sequence_release(result);
    sxml_sequence_release(module);
    return ok;
}

int main(int argc, char **argv) {
    if (argc != 4) {
        fputs("usage: worker BASE_URI PREPROCESSED_URI FUNCTION\n", stderr);
        return 2;
    }
    worker run = {.allocator = sxml_default_allocator()};
    if (sxml_processor_create(
            run.allocator,
            &(sxml_processor_configuration){
                .allocator = run.allocator,
                .resource_resolver = {.operations = &file_resolver},
                .clock = sxml_system_clock(),
                .optional_features = sxml_all_optional_features()},
            &run.processor) != SXML_STATUS_OK ||
        sxml_output_buffer_create(run.allocator,
                                  &(sxml_output_buffer_configuration){.allocator = run.allocator},
                                  &run.output) != SXML_STATUS_OK) {
        return 1;
    }
    sxml_xquery_query *init = query(&run, "warm-init.xq", argv[1]);
    sxml_xquery_query *base = query(&run, "warm-base.xq", argv[1]);
    sxml_xquery_query *edit = query(&run, "warm-edit.xq", argv[1]);
    sxml_byte_view style = read_file("emit.xsl");
    sxml_xslt_stylesheet *sheet = NULL;
    const sxml_status compiled = sxml_xslt_stylesheet_create(
        run.allocator,
        &(sxml_xslt_stylesheet_configuration){.processor = run.processor,
                                              .principal_module_text = style,
                                              .error_record = &run.error},
        &sheet);
    free((void *)style.bytes);
    if (init == NULL || base == NULL || edit == NULL || compiled != SXML_STATUS_OK) {
        failure(&run, "compile worker");
        return 1;
    }

    int ok_source, ok_function, ok;
    sxml_variable_binding bindings[] = {
        {.variable_name = name(&run, NULL, "source"),
         .value = string_value(&run, view(argv[2]), &ok_source)},
        {.variable_name = name(&run, NULL, "function"),
         .value = string_value(&run, view(argv[3]), &ok_function)}};
    sxml_sequence state =
        ok_source && ok_function ? evaluate(&run, init, bindings, 2, &ok) : sxml_sequence_empty();
    sxml_sequence_release(bindings[0].value);
    sxml_sequence_release(bindings[1].value);
    if (!ok_source || !ok_function || !ok) {
        failure(&run, "initialize worker");
        return 1;
    }

    sxml_sequence prefix = string_value(&run, view("edit."), &ok);
    if (!ok) {
        failure(&run, "bind edit ID prefix");
        return 1;
    }
    char *line = NULL;
    size_t capacity = 0;
    sxml_variable_binding initial = {.variable_name = name(&run, NULL, "state"), .value = state};
    sxml_sequence module = evaluate(&run, base, &initial, 1, &ok);
    if (!send_module(&run, sheet, module, ok)) {
        return 1;
    }
    sxml_variable_binding update[] = {
        {.variable_name = name(&run, NULL, "state"), .value = state},
        {.variable_name = name(&run, NULL, "source")},
        {.variable_name = name(&run, "urn:sxml:c-bootstrap:lower", "id-prefix"), .value = prefix}};
    while (getline(&line, &capacity, stdin) >= 0) {
        line[strcspn(line, "\n")] = '\0';
        update[1].value = string_value(&run, view(line), &ok);
        module = ok ? evaluate(&run, edit, update, 3, &ok) : sxml_sequence_empty();
        sxml_sequence_release(update[1].value);
        send_module(&run, sheet, module, ok);
    }
    free(line);
    sxml_sequence_release(prefix);
    sxml_sequence_release(state);
    sxml_xslt_stylesheet_destroy(sheet);
    sxml_xquery_query_destroy(edit);
    sxml_xquery_query_destroy(base);
    sxml_xquery_query_destroy(init);
    sxml_output_buffer_destroy(run.output);
    sxml_processor_destroy(run.processor);
    return 0;
}
