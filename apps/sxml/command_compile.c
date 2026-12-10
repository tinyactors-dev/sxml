/*
 * sxml compile [--language=xpath|xquery|xslt] [--expression=TEXT]
 * [--format=binary|c] [--symbol=NAME] [--param=NAME=VALUE]...
 * [--allow-file-access] [--output=FILE] [--force] [INPUT]:
 * compiles an XPath 4.0 expression, XQuery 4.0 module, or XSLT 4.0
 * stylesheet into a portable .sxmlc program container (binary) or a C
 * static byte-array source file (docs/BYTECODE.md, Task 4b).
 *
 * Golden file: command_xquery.c and command_encode.c.
 */
#include "cli_arguments.h"
#include "program.h"
#include "query_command.h"
#include "sxml/program.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"

#include <string.h>

#define SXML_TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)

static const sxml_byte_view sxml_compile_languages[] = {
    SXML_BYTE_VIEW_INITIALIZER("xpath"),
    SXML_BYTE_VIEW_INITIALIZER("xquery"),
    SXML_BYTE_VIEW_INITIALIZER("xslt"),
};

static const sxml_byte_view sxml_compile_formats[] = {
    SXML_BYTE_VIEW_INITIALIZER("binary"),
    SXML_BYTE_VIEW_INITIALIZER("c"),
};

static const sxml_cli_option sxml_compile_options[] = {
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("language"),
        .short_name = 'l',
        .value_kind = SXML_CLI_VALUE_KIND_CHOICE,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("LANGUAGE"),
        .choices = {.texts = sxml_compile_languages,
                    .text_count =
                        sizeof(sxml_compile_languages) / sizeof(sxml_compile_languages[0])},
        .default_value = {.bytes = NULL, .byte_count = 0},
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Source language: xpath, xquery or xslt (inferred from extension when omitted)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("expression"),
        .short_name = 'e',
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("TEXT"),
        .choices = {.texts = NULL, .text_count = 0},
        .default_value = {.bytes = NULL, .byte_count = 0},
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Compile TEXT directly instead of reading INPUT"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("format"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_CHOICE,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("FORMAT"),
        .choices = {.texts = sxml_compile_formats,
                    .text_count = sizeof(sxml_compile_formats) / sizeof(sxml_compile_formats[0])},
        .default_value = SXML_BYTE_VIEW_INITIALIZER("binary"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Output format: binary (.sxmlc container) or c (static byte array)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("symbol"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("NAME"),
        .choices = {.texts = NULL, .text_count = 0},
        .default_value = SXML_BYTE_VIEW_INITIALIZER("sxml_program_image"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("C identifier name for --format=c"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("param"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("NAME=VALUE"),
        .choices = {.texts = NULL, .text_count = 0},
        .default_value = {.bytes = NULL, .byte_count = 0},
        .multiplicity = SXML_CLI_OPTION_REPEATABLE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Declare external XPath variable $NAME or bind static XSLT parameter $NAME"),
    },
    SXML_QUERY_FILE_ACCESS_OPTION,
    SXML_CODE_LANGUAGE_OPTION,
    SXML_QUERY_OUTPUT_OPTION,
    SXML_QUERY_FORCE_OPTION,
};

static const sxml_cli_positional sxml_compile_positionals[] = {
    {
        .name = SXML_BYTE_VIEW_INITIALIZER("INPUT"),
        .multiplicity = SXML_CLI_POSITIONAL_OPTIONAL,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Source file to compile (.xpath, .xq, .xsl); - reads standard input"),
    },
};

static const sxml_byte_view sxml_compile_examples[] = {
    SXML_BYTE_VIEW_INITIALIZER("sxml compile --output=rules.sxmlc rules.xq"),
    SXML_BYTE_VIEW_INITIALIZER("sxml compile --output=invoice.sxmlc invoice.xsl"),
    SXML_BYTE_VIEW_INITIALIZER(
        "sxml compile --language=xpath --expression='count(//order)' --output=count.sxmlc"),
    SXML_BYTE_VIEW_INITIALIZER(
        "sxml compile --format=c --symbol=invoice_stylesheet --output=invoice.h invoice.xsl"),
};

typedef enum sxml_compile_output_format {
    SXML_COMPILE_OUTPUT_FORMAT_BINARY,
    SXML_COMPILE_OUTPUT_FORMAT_C,
} sxml_compile_output_format;

typedef struct sxml_compile_plan {
    sxml_program_language language;
    sxml_compile_output_format output_format;
    sxml_byte_view symbol_name;
    sxml_byte_view source_text;
    sxml_byte_view source_name;
    sxml_byte_view base_uri;
    bool owns_source_text;
    bool owns_base_uri;
} sxml_compile_plan;

static bool ends_with_ascii_lowercase(sxml_byte_view text, sxml_byte_view suffix) {
    if (text.byte_count < suffix.byte_count) {
        return false;
    }
    const size_t start = text.byte_count - suffix.byte_count;
    for (size_t offset = 0; offset < suffix.byte_count; offset += 1U) {
        uint8_t left = text.bytes[start + offset];
        if (left >= 'A' && left <= 'Z') {
            left = (uint8_t)(left - 'A' + 'a');
        }
        if (left != suffix.bytes[offset]) {
            return false;
        }
    }
    return true;
}

static bool infer_language_from_path(sxml_byte_view path, sxml_program_language *language) {
    if (ends_with_ascii_lowercase(path, SXML_TEXT(".xpath")) ||
        ends_with_ascii_lowercase(path, SXML_TEXT(".xp"))) {
        *language = SXML_PROGRAM_LANGUAGE_XPATH;
        return true;
    }
    if (ends_with_ascii_lowercase(path, SXML_TEXT(".xq")) ||
        ends_with_ascii_lowercase(path, SXML_TEXT(".xqy")) ||
        ends_with_ascii_lowercase(path, SXML_TEXT(".xquery"))) {
        *language = SXML_PROGRAM_LANGUAGE_XQUERY;
        return true;
    }
    if (ends_with_ascii_lowercase(path, SXML_TEXT(".xsl")) ||
        ends_with_ascii_lowercase(path, SXML_TEXT(".xslt"))) {
        *language = SXML_PROGRAM_LANGUAGE_XSLT;
        return true;
    }
    return false;
}

static bool parse_language_name(sxml_byte_view text, sxml_program_language *language) {
    if (sxml_byte_view_equals(text, SXML_TEXT("xpath"))) {
        *language = SXML_PROGRAM_LANGUAGE_XPATH;
        return true;
    }
    if (sxml_byte_view_equals(text, SXML_TEXT("xquery"))) {
        *language = SXML_PROGRAM_LANGUAGE_XQUERY;
        return true;
    }
    if (sxml_byte_view_equals(text, SXML_TEXT("xslt"))) {
        *language = SXML_PROGRAM_LANGUAGE_XSLT;
        return true;
    }
    return false;
}

static void release_compile_plan(sxml_allocator allocator, sxml_compile_plan *plan) {
    if (plan->owns_source_text) {
        sxml_allocator_release(allocator, (void *)plan->source_text.bytes);
    }
    if (plan->owns_base_uri) {
        sxml_allocator_release(allocator, (void *)plan->base_uri.bytes);
    }
    memset(plan, 0, sizeof(*plan));
}

static sxml_cli_exit_code read_compile_plan(const sxml_cli_invocation *invocation,
                                            sxml_compile_plan *plan) {
    memset(plan, 0, sizeof(*plan));
    plan->output_format = SXML_COMPILE_OUTPUT_FORMAT_BINARY;
    plan->symbol_name = SXML_TEXT("sxml_program_image");

    sxml_cli_option_match expression = {.is_present = false, .occurrence_count = 0};
    sxml_cli_option_match language_option = {.is_present = false, .occurrence_count = 0};
    sxml_cli_option_match format_option = {.is_present = false, .occurrence_count = 0};
    sxml_cli_option_match symbol_option = {.is_present = false, .occurrence_count = 0};
    if (sxml_cli_arguments_find_option(
            invocation->arguments,
            (sxml_cli_option_lookup){.long_name = SXML_TEXT("expression"), .occurrence_index = 0},
            &expression) != SXML_STATUS_OK ||
        sxml_cli_arguments_find_option(
            invocation->arguments,
            (sxml_cli_option_lookup){.long_name = SXML_TEXT("language"), .occurrence_index = 0},
            &language_option) != SXML_STATUS_OK ||
        sxml_cli_arguments_find_option(
            invocation->arguments,
            (sxml_cli_option_lookup){.long_name = SXML_TEXT("format"), .occurrence_index = 0},
            &format_option) != SXML_STATUS_OK ||
        sxml_cli_arguments_find_option(
            invocation->arguments,
            (sxml_cli_option_lookup){.long_name = SXML_TEXT("symbol"), .occurrence_index = 0},
            &symbol_option) != SXML_STATUS_OK) {
        return SXML_CLI_EXIT_INTERNAL_ERROR;
    }

    const bool has_file = sxml_cli_arguments_positional_count(invocation->arguments) > 0;
    if (has_file == expression.is_present) {
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("give exactly one of INPUT and --expression"));
    }
    if (format_option.is_present && sxml_byte_view_equals(format_option.value, SXML_TEXT("c"))) {
        plan->output_format = SXML_COMPILE_OUTPUT_FORMAT_C;
    }
    if (symbol_option.is_present) {
        plan->symbol_name = symbol_option.value;
    }

    sxml_byte_view file_path = {.bytes = NULL, .byte_count = 0};
    if (has_file &&
        sxml_cli_arguments_get_positional(invocation->arguments, 0, &file_path) != SXML_STATUS_OK) {
        return SXML_CLI_EXIT_INTERNAL_ERROR;
    }

    if (language_option.is_present) {
        if (!parse_language_name(language_option.value, &plan->language)) {
            return SXML_CLI_EXIT_USAGE_ERROR;
        }
    } else if (!has_file || sxml_byte_view_equals(file_path, SXML_TEXT("-")) ||
               !infer_language_from_path(file_path, &plan->language)) {
        return sxml_cli_invocation_report_usage_error(
            invocation,
            SXML_TEXT("give --language=xpath|xquery|xslt when the language cannot be inferred from "
                      "the file extension"));
    }

    if (expression.is_present) {
        plan->source_text = expression.value;
        plan->source_name = SXML_TEXT("expression");
        return SXML_CLI_EXIT_SUCCESS;
    }

    sxml_byte_view contents = {.bytes = NULL, .byte_count = 0};
    const sxml_status read_status = sxml_cli_file_reader_read(
        invocation->file_reader,
        &(sxml_cli_file_read_request){.path = file_path, .allocator = invocation->allocator},
        &contents);
    if (read_status != SXML_STATUS_OK) {
        sxml_cli_writer *error = invocation->standard_error;
        sxml_cli_writer_write(error, invocation->program->name);
        sxml_cli_writer_write(error, SXML_TEXT(" compile: cannot read "));
        sxml_cli_writer_write_quoted(error, file_path);
        sxml_cli_writer_write_byte(error, '\n');
        return read_status == SXML_STATUS_INPUT_OUTPUT_FAILED ? SXML_CLI_EXIT_INPUT_OUTPUT_ERROR
                                                              : SXML_CLI_EXIT_INTERNAL_ERROR;
    }
    plan->source_text = contents;
    plan->source_name = file_path;
    plan->owns_source_text = true;

    if (!sxml_byte_view_equals(file_path, SXML_TEXT("-"))) {
        const sxml_status uri_status =
            sxml_query_make_file_uri(invocation, file_path, &plan->base_uri);
        if (uri_status != SXML_STATUS_OK) {
            release_compile_plan(invocation->allocator, plan);
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        plan->owns_base_uri = true;
    }
    return SXML_CLI_EXIT_SUCCESS;
}

static sxml_status write_compiled_output(sxml_query_run *run, const sxml_compile_plan *plan,
                                         sxml_byte_view image_bytes) {
    const sxml_output_stream output_stream = sxml_query_run_output_stream(run);
    if (plan->output_format == SXML_COMPILE_OUTPUT_FORMAT_C) {
        return sxml_program_image_write_c_source(
            &(sxml_program_c_source_request){.image_bytes = image_bytes,
                                             .symbol_name = plan->symbol_name},
            output_stream);
    }
    return output_stream.operations->write(output_stream.state, image_bytes);
}

static sxml_cli_exit_code compile_and_emit(sxml_query_run *run, const sxml_compile_plan *plan) {
    const sxml_cli_invocation *invocation = run->invocation;
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));

    sxml_output_buffer *image_buffer = NULL;
    sxml_status status = sxml_output_buffer_create(
        invocation->allocator,
        &(sxml_output_buffer_configuration){.allocator = invocation->allocator}, &image_buffer);
    if (status != SXML_STATUS_OK) {
        return SXML_CLI_EXIT_INTERNAL_ERROR;
    }
    const sxml_output_stream buffer_stream = sxml_output_buffer_as_output_stream(image_buffer);

    switch (plan->language) {
    case SXML_PROGRAM_LANGUAGE_NONE:
        status = SXML_STATUS_INVALID_ARGUMENT;
        break;
    case SXML_PROGRAM_LANGUAGE_XPATH: {
        sxml_static_context_configuration static_context = sxml_query_run_static_context(run);
        if (plan->base_uri.byte_count > 0) {
            static_context.static_base_uri = plan->base_uri;
        }
        sxml_xpath_expression *expression = NULL;
        status = sxml_xpath_expression_create(
            invocation->allocator,
            &(sxml_xpath_expression_configuration){.processor = run->processor,
                                                   .expression_text = plan->source_text,
                                                   .source_name = plan->source_name,
                                                   .static_context = static_context,
                                                   .error_record = &error_record},
            &expression);
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_expression_save(expression, buffer_stream);
        }
        sxml_xpath_expression_destroy(expression);
        break;
    }
    case SXML_PROGRAM_LANGUAGE_XQUERY: {
        sxml_static_context_configuration static_context = sxml_query_run_static_context(run);
        if (plan->base_uri.byte_count > 0) {
            static_context.static_base_uri = plan->base_uri;
        }
        sxml_xquery_query *query = NULL;
        status = sxml_xquery_query_create(
            invocation->allocator,
            &(sxml_xquery_query_configuration){.processor = run->processor,
                                               .expression_text = plan->source_text,
                                               .source_name = plan->source_name,
                                               .static_context = static_context,
                                               .error_record = &error_record},
            &query);
        if (status == SXML_STATUS_OK) {
            status = sxml_xquery_query_save(query, buffer_stream);
        }
        sxml_xquery_query_destroy(query);
        break;
    }
    case SXML_PROGRAM_LANGUAGE_XSLT: {
        const sxml_dynamic_context_configuration parameters = sxml_query_run_dynamic_context(run);
        sxml_xslt_stylesheet *stylesheet = NULL;
        status = sxml_xslt_stylesheet_create(
            invocation->allocator,
            &(sxml_xslt_stylesheet_configuration){
                .processor = run->processor,
                .principal_module_text = plan->source_text,
                .source_name = plan->source_name,
                .static_parameters = parameters.variable_bindings,
                .static_context = {.static_base_uri = plan->base_uri.byte_count > 0
                                                          ? plan->base_uri
                                                          : run->static_base_uri},
                .principal_module_source = SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT,
                .error_record = &error_record},
            &stylesheet);
        if (status == SXML_STATUS_OK) {
            status = sxml_xslt_stylesheet_save(stylesheet, buffer_stream);
        }
        sxml_xslt_stylesheet_destroy(stylesheet);
        break;
    }
    }

    if (status == SXML_STATUS_OK) {
        status = write_compiled_output(run, plan, sxml_output_buffer_get_bytes(image_buffer));
        if (status == SXML_STATUS_INVALID_ARGUMENT &&
            plan->output_format == SXML_COMPILE_OUTPUT_FORMAT_C) {
            sxml_output_buffer_destroy(image_buffer);
            return sxml_cli_invocation_report_usage_error(
                invocation, SXML_TEXT("--symbol must be a valid C identifier"));
        }
    }
    sxml_output_buffer_destroy(image_buffer);

    if (status == SXML_STATUS_OK) {
        return SXML_CLI_EXIT_SUCCESS;
    }
    return sxml_query_run_fail(run, &(sxml_query_failure){.source_name = plan->source_name,
                                                          .error_record = &error_record,
                                                          .status = status});
}

static sxml_cli_exit_code sxml_run_compile_command(const sxml_cli_invocation *invocation) {
    sxml_compile_plan plan;
    sxml_cli_exit_code exit_code = read_compile_plan(invocation, &plan);
    if (exit_code != SXML_CLI_EXIT_SUCCESS) {
        return exit_code;
    }
    sxml_query_run run;
    memset(&run, 0, sizeof(run));
    run.invocation = invocation;
    run.command_name = SXML_TEXT("compile");
    run.parameter_binding = plan.language == SXML_PROGRAM_LANGUAGE_XPATH
                                ? SXML_PARAMETER_BINDING_DECLARE
                                : SXML_PARAMETER_BINDING_BIND;
    exit_code = sxml_query_run_start(&run);
    if (exit_code == SXML_CLI_EXIT_SUCCESS) {
        exit_code = compile_and_emit(&run, &plan);
    }
    exit_code = sxml_query_run_finish(&run, exit_code);
    release_compile_plan(invocation->allocator, &plan);
    return exit_code;
}

const sxml_cli_command sxml_compile_command = {
    .name = SXML_BYTE_VIEW_INITIALIZER("compile"),
    .summary = SXML_BYTE_VIEW_INITIALIZER(
        "Precompile XPath, XQuery or XSLT to a .sxmlc container or C source"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Compiles an XPath 4.0 expression, XQuery 4.0 main module or XSLT 4.0\n"
        "stylesheet into a portable .sxmlc binary container (the default) or a\n"
        "C source file holding a static const uint8_t byte array (--format=c).\n"
        "The compiled image can be loaded directly by sxml xpath --compiled,\n"
        "sxml xquery, sxml transform, or the sxml_*_load C APIs without\n"
        "reparsing or re-lowering the source.\n"
        "\n"
        "--language=xpath|xquery|xslt (-l) names the source language; when\n"
        "omitted, it is inferred from INPUT's extension (.xpath, .xp, .xq,\n"
        ".xqy, .xquery, .xsl, .xslt). --expression=TEXT (-e) compiles inline\n"
        "text instead of reading a file. --symbol=NAME sets the C array name\n"
        "for --format=c (default sxml_program_image).\n"
        "\n"
        "--output=FILE (-o FILE) writes the output to FILE instead of standard\n"
        "output, only when compilation succeeds; an existing file is replaced\n"
        "only with --force.\n"
        "\n"
        "Exit status: 0 on success, 1 on a compile error, 2 for a usage error,\n"
        "3 when a file cannot be read or written."),
    .options = sxml_compile_options,
    .option_count = sizeof sxml_compile_options / sizeof sxml_compile_options[0],
    .positionals = sxml_compile_positionals,
    .positional_count = sizeof sxml_compile_positionals / sizeof sxml_compile_positionals[0],
    .examples = {.texts = sxml_compile_examples,
                 .text_count = sizeof sxml_compile_examples / sizeof sxml_compile_examples[0]},
    .run = sxml_run_compile_command,
};
