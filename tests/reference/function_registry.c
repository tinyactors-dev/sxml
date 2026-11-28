/*
 * sxml-function-registry: writes every function sxml registers as XML on
 * standard output, for the function reference of the website
 * (website/reference, tools/reference/build.py, D335). A developer tool, not
 * part of the library: it reads the library part registry
 * (src/function_library_parts_internal.h, D45, D101) and the library
 * functions of every optional feature (D191), including the EXPath File
 * feature that sxml_all_optional_features() leaves out (D184).
 *
 * Golden file: tests/function_library_parts_test.c, which walks the same
 * registry.
 *
 * Output (one <function> per row; a row serves the arities from its
 * required parameter count up to its parameter count):
 *
 *   <registry>
 *     <function namespace="URI" name="NCName" source="part:numeric"
 *               languages="xpath xquery xslt" variadic="false">
 *       <parameter name="value" type="xs:numeric?" default="required"/>
 *       <result type="xs:numeric?"/>
 *     </function>
 *   </registry>
 */
#include "function_library_internal.h"
#include "function_library_parts_internal.h"
#include "optional_feature_internal.h"
#include "sxml/memory.h"
#include "sxml/name.h"
#include "sxml/processor.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static const char *const sxml_reference_default_names[] = {
    [SXML_PARAMETER_DEFAULT_REQUIRED] = "required",
    [SXML_PARAMETER_DEFAULT_CONTEXT_VALUE] = "context-value",
    [SXML_PARAMETER_DEFAULT_SUPPLIED_BY_BODY] = "supplied",
    [SXML_PARAMETER_DEFAULT_CURRENT_ITEM] = "current-item",
    [SXML_PARAMETER_DEFAULT_CONTEXT_VARIABLE] = "context-variable",
    [SXML_PARAMETER_DEFAULT_EXPRESSION] = "expression",
};

/* Standard output, and whether a write to it failed: every write goes
   through the two functions below, and main reports a failure once. */
typedef struct sxml_reference_output {
    FILE *stream;
    bool failed;
} sxml_reference_output;

static void sxml_reference_write_bytes(sxml_reference_output *output, sxml_byte_view text) {
    if (text.byte_count > 0 &&
        fwrite(text.bytes, 1, text.byte_count, output->stream) != text.byte_count) {
        output->failed = true;
    }
}

static void sxml_reference_write(sxml_reference_output *output, const char *text) {
    sxml_reference_write_bytes(
        output, (sxml_byte_view){.bytes = (const uint8_t *)text, .byte_count = strlen(text)});
}

/* Writes text with the characters XML attributes need escaped. */
static void sxml_reference_write_escaped(sxml_reference_output *output, sxml_byte_view text) {
    size_t run_start = 0;
    for (size_t byte_index = 0; byte_index < text.byte_count; byte_index += 1) {
        const uint8_t byte = text.bytes[byte_index];
        const char *escape = byte == '&'   ? "&amp;"
                             : byte == '<' ? "&lt;"
                             : byte == '"' ? "&quot;"
                                           : NULL;
        if (escape != NULL) {
            sxml_reference_write_bytes(
                output, (sxml_byte_view){.bytes = text.bytes + run_start,
                                         .byte_count = byte_index - run_start});
            sxml_reference_write(output, escape);
            run_start = byte_index + 1;
        }
    }
    sxml_reference_write_bytes(output,
                               (sxml_byte_view){.bytes = text.bytes + run_start,
                                                .byte_count = text.byte_count - run_start});
}

/* Where a row comes from: a part or a feature, and the languages; the
   name pool that knows the well-known namespace URIs; and the output. */
typedef struct sxml_reference_source {
    const char *source_kind;
    sxml_byte_view source_name;
    sxml_language_set languages;
    const sxml_name_pool *name_pool;
    sxml_reference_output *output;
} sxml_reference_source;

static void sxml_reference_write_row(const sxml_native_function *row,
                                     const sxml_reference_source *source) {
    sxml_reference_output *output = source->output;
    sxml_byte_view namespace_uri = {.bytes = NULL, .byte_count = 0};
    if (sxml_name_pool_get_namespace_uri(
            source->name_pool,
            (sxml_namespace_uri_identifier){.index = (uint32_t)row->function_namespace},
            &namespace_uri) != SXML_STATUS_OK) {
        namespace_uri = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    }
    sxml_reference_write(output, "  <function namespace=\"");
    sxml_reference_write_escaped(output, namespace_uri);
    sxml_reference_write(output, "\" name=\"");
    sxml_reference_write_escaped(output, row->local_name);
    sxml_reference_write(output, "\" source=\"");
    sxml_reference_write(output, source->source_kind);
    sxml_reference_write(output, ":");
    sxml_reference_write_escaped(output, source->source_name);
    sxml_reference_write(output, "\" languages=\"");
    static const struct {
        sxml_language language;
        const char *language_name;
    } language_names[] = {
        {SXML_LANGUAGE_XPATH, "xpath"},
        {SXML_LANGUAGE_XQUERY, "xquery"},
        {SXML_LANGUAGE_XSLT, "xslt"},
    };
    const char *separator = "";
    for (size_t language_index = 0;
         language_index < sizeof(language_names) / sizeof(language_names[0]);
         language_index += 1) {
        if ((source->languages & (sxml_language_set)language_names[language_index].language) != 0) {
            sxml_reference_write(output, separator);
            sxml_reference_write(output, language_names[language_index].language_name);
            separator = " ";
        }
    }
    sxml_reference_write(output, "\" variadic=\"");
    sxml_reference_write(output,
                         (row->properties & SXML_NATIVE_FUNCTION_IS_VARIADIC) != 0 ? "true" : "false");
    sxml_reference_write(output, "\">\n");
    for (size_t parameter_index = 0;
         parameter_index < row->parameters.function_parameter_count; parameter_index += 1) {
        const sxml_function_parameter *parameter =
            &row->parameters.function_parameters[parameter_index];
        const size_t default_index = (size_t)parameter->parameter_default;
        sxml_reference_write(output, "    <parameter name=\"");
        sxml_reference_write_escaped(output, parameter->parameter_name);
        sxml_reference_write(output, "\" type=\"");
        sxml_reference_write_escaped(output, parameter->parameter_type);
        sxml_reference_write(output, "\" default=\"");
        sxml_reference_write(output,
                             default_index < sizeof(sxml_reference_default_names) /
                                                 sizeof(sxml_reference_default_names[0])
                                 ? sxml_reference_default_names[default_index]
                                 : "unknown");
        sxml_reference_write(output, "\"/>\n");
    }
    sxml_reference_write(output, "    <result type=\"");
    sxml_reference_write_escaped(output, row->result_type);
    sxml_reference_write(output, "\"/>\n  </function>\n");
}

static void sxml_reference_write_view(const sxml_native_function_view *view,
                                      const sxml_reference_source *source) {
    if (view == NULL) {
        return;
    }
    for (size_t row_index = 0; row_index < view->native_function_count; row_index += 1) {
        sxml_reference_write_row(&view->native_functions[row_index], source);
    }
}

static void sxml_reference_write_feature(sxml_optional_feature feature,
                                         const sxml_reference_source *template_source) {
    const sxml_optional_feature_definition *definition = feature.definition;
    if (definition == NULL || definition->library_functions == NULL) {
        return;
    }
    const sxml_reference_source source = {.source_kind = "feature",
                                          .source_name = definition->feature_name,
                                          .languages = SXML_LANGUAGE_SET_ALL,
                                          .name_pool = template_source->name_pool,
                                          .output = template_source->output};
    sxml_reference_write_view(definition->library_functions, &source);
}

int main(void) {
    const sxml_name_pool_configuration name_pool_configuration = {
        .allocator = sxml_default_allocator(), .maximum_byte_count = 0};
    sxml_name_pool *name_pool = NULL;
    if (sxml_name_pool_create(sxml_default_allocator(), &name_pool_configuration, &name_pool) !=
        SXML_STATUS_OK) {
        return 1;
    }
    sxml_reference_output output = {.stream = stdout, .failed = false};
    const sxml_reference_source feature_source = {
        .source_kind = "feature",
        .source_name = {.bytes = NULL, .byte_count = 0},
        .languages = SXML_LANGUAGE_SET_ALL,
        .name_pool = name_pool,
        .output = &output};
    sxml_reference_write(&output, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<registry>\n");
    const sxml_function_library_part_view parts = sxml_function_library_registered_parts();
    for (size_t part_index = 0; part_index < parts.part_count; part_index += 1) {
        const sxml_function_library_part *part = &parts.parts[part_index];
        const sxml_reference_source source = {.source_kind = "part",
                                              .source_name = part->part_name,
                                              .languages = part->languages,
                                              .name_pool = name_pool,
                                              .output = &output};
        sxml_reference_write_view(part->native_functions, &source);
    }
    const sxml_optional_feature_view features = sxml_all_optional_features();
    for (size_t feature_index = 0; feature_index < features.optional_feature_count;
         feature_index += 1) {
        sxml_reference_write_feature(features.optional_features[feature_index], &feature_source);
    }
    sxml_reference_write_feature(sxml_expath_file_feature(), &feature_source);
    sxml_reference_write(&output, "</registry>\n");
    sxml_name_pool_destroy(name_pool);
    if (fflush(stdout) != 0) {
        output.failed = true;
    }
    return output.failed ? 1 : 0;
}
