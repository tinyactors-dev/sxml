#define _POSIX_C_SOURCE 200809L
#include "sxml_host.h"
#include "sxml/xslt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static sxml_byte_view view(const char *text) {
    return (sxml_byte_view){(const unsigned char *)text, strlen(text)};
}

static sxml_byte_view read_file(const char *path, sxml_host_processor *processor) {
    sxml_byte_view result = {0};
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return result;
    }
    if (fseek(file, 0, SEEK_END) == 0) {
        long size = ftell(file);
        if (size >= 0 && fseek(file, 0, SEEK_SET) == 0) {
            size_t length = (size_t)size;
            unsigned char *data = processor != NULL
                ? sxml_host_allocate(processor, length + 1)
                : malloc(length + 1);
            if (data != NULL && fread(data, 1, length, file) == length) {
                result = (sxml_byte_view){data, length};
            } else if (processor != NULL) {
                sxml_host_release(processor, data);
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

static uint32_t resolve(void *state, const sxml_host_resource_request *request,
                        sxml_host_resource *resource) {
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
    resource->content = read_file(path, request->processor);
    free(path);
    resource->resource_form = resource->content.bytes != NULL
        ? SXML_RESOURCE_FORM_BYTES : SXML_RESOURCE_FORM_NONE;
    return SXML_STATUS_OK;
}

static void failure(sxml_host_processor *processor, const char *phase) {
    const sxml_host_error *error = sxml_host_error_of(processor);
    fprintf(stderr, "%s: %.*s\n", phase, (int)error->description.byte_count,
            error->description.byte_count ? (const char *)error->description.bytes : "");
}

static sxml_host_query *query(sxml_host_processor *processor, const char *path,
                              const char *base_uri) {
    sxml_byte_view text = read_file(path, NULL);
    if (text.bytes == NULL) {
        perror(path);
        return NULL;
    }
    sxml_host_query *compiled = sxml_host_query_compile(processor, &(sxml_host_query_compile_request){
        .query_text = text, .static_base_uri = view(base_uri)});
    free((void *)text.bytes);
    return compiled;
}

static sxml_host_value *evaluate(sxml_host_query *compiled, sxml_host_binding *bindings,
                                 size_t count) {
    return sxml_host_query_evaluate(compiled, &(sxml_host_query_evaluate_request){
        .variables = {bindings, count}});
}

static int send_module(sxml_host_processor *processor, sxml_host_stylesheet *sheet,
                       sxml_host_value *module) {
    sxml_host_value *result = module != NULL ? sxml_host_stylesheet_transform(
        sheet, &(sxml_host_transform_request){
            .initial_match_selection = module, .selects_unnamed_mode = 1,
            .invocation_kind = SXML_XSLT_INVOCATION_KIND_APPLY_TEMPLATES,
            .result_delivery = SXML_XSLT_RESULT_DELIVERY_SERIALIZED}) : NULL;
    int ok = result != NULL;
    if (ok) {
        const sxml_byte_view *output = sxml_host_output_of(processor);
        ok = printf("%zu\n", output->byte_count) >= 0 &&
            fwrite(output->bytes, 1, output->byte_count, stdout) == output->byte_count;
    } else {
        failure(processor, "emit module");
        puts("0");
    }
    ok = fflush(stdout) == 0 && ok;
    sxml_host_value_release(result);
    sxml_host_value_release(module);
    return ok;
}

int main(int argc, char **argv) {
    if (argc != 4) {
        fputs("usage: worker BASE_URI PREPROCESSED_URI FUNCTION\n", stderr);
        return 2;
    }
    sxml_host_processor *processor = sxml_host_processor_create(&(sxml_host_processor_configuration){
        .feature_mask = UINT32_MAX, .resolver = {.resolve = resolve}});
    if (processor == NULL) {
        return 1;
    }
    sxml_host_query *init = query(processor, "warm-init.xq", argv[1]);
    sxml_host_query *base = query(processor, "warm-base.xq", argv[1]);
    sxml_host_query *edit = query(processor, "warm-edit.xq", argv[1]);
    sxml_byte_view style = read_file("emit.xsl", NULL);
    sxml_host_stylesheet *sheet = sxml_host_stylesheet_compile(
        processor, &(sxml_host_stylesheet_compile_request){.stylesheet_text = style});
    free((void *)style.bytes);
    if (init == NULL || base == NULL || edit == NULL || sheet == NULL) {
        failure(processor, "compile worker");
        return 1;
    }

    sxml_byte_view source_text = view(argv[2]);
    sxml_byte_view function_text = view(argv[3]);
    sxml_host_value *source = sxml_host_string(processor, &source_text);
    sxml_host_value *function = sxml_host_string(processor, &function_text);
    sxml_host_binding bindings[] = {
        {{.local_name = view("source")}, source}, {{.local_name = view("function")}, function}
    };
    sxml_host_value *state = evaluate(init, bindings, 2);
    sxml_host_value_release(source);
    sxml_host_value_release(function);
    if (state == NULL) {
        failure(processor, "initialize worker");
        return 1;
    }

    sxml_byte_view prefix_text = view("edit.");
    sxml_host_value *prefix = sxml_host_string(processor, &prefix_text);
    if (prefix == NULL) {
        failure(processor, "bind edit ID prefix");
        return 1;
    }
    char *line = NULL;
    size_t capacity = 0;
    sxml_host_binding initial = {{.local_name = view("state")}, state};
    if (!send_module(processor, sheet, evaluate(base, &initial, 1))) {
        return 1;
    }
    while (getline(&line, &capacity, stdin) >= 0) {
        line[strcspn(line, "\n")] = '\0';
        sxml_byte_view input = view(line);
        source = sxml_host_string(processor, &input);
        sxml_host_binding update[] = {
            {{.local_name = view("state")}, state},
            {{.local_name = view("source")}, source},
            {{.namespace_uri = view("urn:sxml:c-bootstrap:lower"), .local_name = view("id-prefix")}, prefix}
        };
        sxml_host_value *module = source != NULL ? evaluate(edit, update, 3) : NULL;
        sxml_host_value_release(source);
        send_module(processor, sheet, module);
    }
    free(line);
    sxml_host_value_release(prefix);
    sxml_host_value_release(state);
    sxml_host_stylesheet_destroy(sheet);
    sxml_host_query_destroy(edit);
    sxml_host_query_destroy(base);
    sxml_host_query_destroy(init);
    return sxml_host_processor_destroy(processor) != 0;
}
