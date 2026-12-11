/*
 * sxml run [--entry=URI] [--language=xpath|xquery|xslt|schematron]
 * [--context-item=FILE] [--allow-file-access] [--output=FILE] [--force]
 * BUNDLE [INPUT]
 *
 * Opens a `.fast` SXML application bundle, mounts it as the
 * processor's resource resolver, and executes its entrypoint (or --entry=URI)
 * directly from precompiled `.sxmlc` bytecode (docs/BUNDLES.md).
 */
#include "cli_arguments.h"
#include "program.h"
#include "query_command.h"
#include "sxml/bundle.h"
#include "sxml/program.h"
#include "sxml/schematron.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SXML_TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)

static const sxml_byte_view sxml_run_languages[] = {
    SXML_BYTE_VIEW_INITIALIZER("xpath"),
    SXML_BYTE_VIEW_INITIALIZER("xquery"),
    SXML_BYTE_VIEW_INITIALIZER("xslt"),
    SXML_BYTE_VIEW_INITIALIZER("schematron"),
};

static const sxml_cli_option sxml_run_options[] = {
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("entry"),
        .short_name = 'e',
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("URI"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Logical entry URI to execute (defaults to bundle entrypoint)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("language"),
        .short_name = 'l',
        .value_kind = SXML_CLI_VALUE_KIND_CHOICE,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("LANGUAGE"),
        .choices = {.texts = sxml_run_languages,
                    .text_count = sizeof sxml_run_languages / sizeof sxml_run_languages[0]},
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Override entrypoint language: xpath, xquery, xslt or schematron"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("context-item"),
        .short_name = 'c',
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("FILE"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("XML input document bound as context item"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("param"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("NAME=VALUE"),
        .multiplicity = SXML_CLI_OPTION_REPEATABLE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Bind external variable or stylesheet parameter $NAME to xs:untypedAtomic(VALUE)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("method"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_CHOICE,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("METHOD"),
        .choices = {.texts = sxml_query_methods, .text_count = SXML_QUERY_METHOD_COUNT},
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Serialization method for the result"),
    },
    SXML_QUERY_FILE_ACCESS_OPTION,
    SXML_CODE_LANGUAGE_OPTION,
    SXML_QUERY_OUTPUT_OPTION,
    SXML_QUERY_FORCE_OPTION,
};

static const sxml_cli_positional sxml_run_positionals[] = {
    {
        .name = SXML_BYTE_VIEW_INITIALIZER("BUNDLE"),
        .multiplicity = SXML_CLI_POSITIONAL_EXACTLY_ONE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Application bundle (.fast, or - for stdin)"),
    },
    {
        .name = SXML_BYTE_VIEW_INITIALIZER("INPUT"),
        .multiplicity = SXML_CLI_POSITIONAL_OPTIONAL,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Optional input XML document (or - for stdin)"),
    },
};

static const sxml_byte_view sxml_run_examples[] = {
    SXML_BYTE_VIEW_INITIALIZER("sxml run app.fast"),
    SXML_BYTE_VIEW_INITIALIZER("sxml run app.fast invoice.xml"),
    SXML_BYTE_VIEW_INITIALIZER("sxml run --entry=urn:app/validate.sch app.fast invoice.xml"),
};

static bool run_views_equal(sxml_byte_view left, sxml_byte_view right) {
    return left.byte_count == right.byte_count &&
           (left.byte_count == 0 || memcmp(left.bytes, right.bytes, left.byte_count) == 0);
}

static sxml_program_language run_language_from_kind(sxml_bundle_entry_kind kind) {
    switch (kind) {
    case SXML_BUNDLE_ENTRY_KIND_XPATH:
        return SXML_PROGRAM_LANGUAGE_XPATH;
    case SXML_BUNDLE_ENTRY_KIND_XQUERY:
        return SXML_PROGRAM_LANGUAGE_XQUERY;
    case SXML_BUNDLE_ENTRY_KIND_XSLT:
        return SXML_PROGRAM_LANGUAGE_XSLT;
    case SXML_BUNDLE_ENTRY_KIND_SCHEMATRON:
        return SXML_PROGRAM_LANGUAGE_SCHEMATRON;
    case SXML_BUNDLE_ENTRY_KIND_NONE:
    case SXML_BUNDLE_ENTRY_KIND_XML:
    case SXML_BUNDLE_ENTRY_KIND_JSON:
    case SXML_BUNDLE_ENTRY_KIND_TEXT:
    case SXML_BUNDLE_ENTRY_KIND_BINARY:
    case SXML_BUNDLE_ENTRY_KIND_SCHEMA:
    case SXML_BUNDLE_ENTRY_KIND_IXML:
    case SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA:
    case SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA:
    case SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA:
        return SXML_PROGRAM_LANGUAGE_NONE;
    }
    return SXML_PROGRAM_LANGUAGE_NONE;
}

static sxml_program_language run_parse_language(sxml_byte_view text) {
    if (run_views_equal(text, SXML_TEXT("xpath"))) {
        return SXML_PROGRAM_LANGUAGE_XPATH;
    }
    if (run_views_equal(text, SXML_TEXT("xquery"))) {
        return SXML_PROGRAM_LANGUAGE_XQUERY;
    }
    if (run_views_equal(text, SXML_TEXT("xslt"))) {
        return SXML_PROGRAM_LANGUAGE_XSLT;
    }
    if (run_views_equal(text, SXML_TEXT("schematron"))) {
        return SXML_PROGRAM_LANGUAGE_SCHEMATRON;
    }
    return SXML_PROGRAM_LANGUAGE_NONE;
}

static bool run_find_option(const sxml_cli_invocation *invocation, sxml_byte_view name,
                            sxml_byte_view *value) {
    sxml_cli_option_match match = {0};
    if (sxml_cli_arguments_find_option(
            invocation->arguments,
            (sxml_cli_option_lookup){.long_name = name, .occurrence_index = 0}, &match) !=
            SXML_STATUS_OK ||
        !match.is_present) {
        return false;
    }
    *value = match.value;
    return true;
}

static sxml_cli_exit_code run_report_error(const sxml_cli_invocation *invocation,
                                           sxml_byte_view target, sxml_byte_view message) {
    sxml_cli_writer *error = invocation->standard_error;
    sxml_cli_writer_write(error, invocation->program->name);
    sxml_cli_writer_write(error, SXML_TEXT(" run: "));
    sxml_cli_writer_write(error, message);
    if (target.byte_count > 0U) {
        sxml_cli_writer_write(error, SXML_TEXT(" "));
        sxml_cli_writer_write_quoted(error, target);
    }
    sxml_cli_writer_write_byte(error, '\n');
    return SXML_CLI_EXIT_OPERATION_FAILED;
}

static sxml_cli_exit_code execute_bundle_entry(sxml_query_run *run, const sxml_bundle *bundle,
                                               sxml_byte_view entry_uri) {
    const sxml_cli_invocation *invocation = run->invocation;
    const sxml_allocator allocator = invocation->allocator;

    size_t entry_index = 0;
    if (sxml_bundle_find_uri(bundle, entry_uri, &entry_index) != SXML_STATUS_OK) {
        return run_report_error(invocation, entry_uri, SXML_TEXT("entry URI not found in bundle"));
    }
    sxml_bundle_entry_info entry_info = {0};
    sxml_byte_view payload = {0};
    if (sxml_bundle_get_entry(bundle, entry_index, &entry_info) != SXML_STATUS_OK ||
        sxml_bundle_read_entry(bundle, entry_index, &payload) != SXML_STATUS_OK) {
        return SXML_CLI_EXIT_INTERNAL_ERROR;
    }

    sxml_program_language language = run_language_from_kind(entry_info.kind);
    sxml_byte_view lang_option = {0};
    if (run_find_option(invocation, SXML_TEXT("language"), &lang_option)) {
        language = run_parse_language(lang_option);
    }
    if (language == SXML_PROGRAM_LANGUAGE_NONE) {
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("selected bundle entry is not an executable program"));
    }

    /* Optional input document from positional INPUT or --context-item=FILE. */
    bool has_input_doc = false;
    sxml_item input_doc = {0};
    sxml_byte_view input_path = {0};
    if (sxml_cli_arguments_positional_count(invocation->arguments) >= 2U) {
        (void)sxml_cli_arguments_get_positional(invocation->arguments, 1U, &input_path);
    } else {
        (void)run_find_option(invocation, SXML_TEXT("context-item"), &input_path);
    }
    if (input_path.byte_count > 0U) {
        const sxml_cli_exit_code parse_exit =
            sxml_query_run_parse_document(run, input_path, &input_doc);
        if (parse_exit != SXML_CLI_EXIT_SUCCESS) {
            return parse_exit;
        }
        has_input_doc = true;
    }

    sxml_serialization_parameters serialization_parameters;
    memset(&serialization_parameters, 0, sizeof serialization_parameters);
    serialization_parameters.serialization_method = SXML_SERIALIZATION_METHOD_ADAPTIVE;
    sxml_serialization_method explicit_method = SXML_SERIALIZATION_METHOD_ADAPTIVE;
    if (sxml_query_find_method(invocation, &explicit_method)) {
        serialization_parameters.serialization_method = explicit_method;
    }

    const bool is_compiled = sxml_program_image_has_magic(payload);
    sxml_error_record error_record = {0};
    sxml_status status = SXML_STATUS_OK;

    switch (language) {
    case SXML_PROGRAM_LANGUAGE_XPATH: {
        sxml_xpath_expression *expr = NULL;
        if (is_compiled) {
            status = sxml_xpath_expression_load(
                allocator,
                &(sxml_program_load_request){.processor = run->processor, .image_bytes = payload},
                &expr);
        } else {
            status = sxml_xpath_expression_create(
                allocator,
                &(sxml_xpath_expression_configuration){.processor = run->processor,
                                                       .expression_text = payload,
                                                       .source_name = entry_info.uri,
                                                       .error_record = &error_record},
                &expr);
        }
        sxml_sequence result = {0};
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_expression_evaluate(
                expr,
                &(sxml_xpath_evaluation_request){
                    .dynamic_context = {.has_context_value = has_input_doc,
                                        .context_value = has_input_doc
                                                             ? sxml_sequence_from_item(input_doc)
                                                             : (sxml_sequence){0},
                                        .variable_bindings = {.variable_bindings = run->bindings,
                                                              .variable_binding_count =
                                                                  run->parameter_count}},
                    .error_record = &error_record},
                &result);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_query_run_write(
                run, &(sxml_query_output){.result = result,
                                          .serialization_parameters = serialization_parameters,
                                          .error_record = &error_record});
        }
        sxml_sequence_release(result);
        sxml_xpath_expression_destroy(expr);
        break;
    }
    case SXML_PROGRAM_LANGUAGE_XQUERY: {
        sxml_xquery_query *query = NULL;
        if (is_compiled) {
            status = sxml_xquery_query_load(
                allocator,
                &(sxml_program_load_request){.processor = run->processor, .image_bytes = payload},
                &query);
        } else {
            status = sxml_xquery_query_create(
                allocator,
                &(sxml_xquery_query_configuration){.processor = run->processor,
                                                   .expression_text = payload,
                                                   .source_name = entry_info.uri,
                                                   .error_record = &error_record},
                &query);
        }
        sxml_sequence result = {0};
        if (status == SXML_STATUS_OK) {
            status = sxml_xquery_query_evaluate(
                query,
                &(sxml_xquery_evaluation_request){
                    .dynamic_context = {.has_context_value = has_input_doc,
                                        .context_value = has_input_doc
                                                             ? sxml_sequence_from_item(input_doc)
                                                             : (sxml_sequence){0},
                                        .variable_bindings = {.variable_bindings = run->bindings,
                                                              .variable_binding_count =
                                                                  run->parameter_count}},
                    .error_record = &error_record},
                &result);
        }
        if (status == SXML_STATUS_OK) {
            sxml_serialization_parameters params =
                sxml_xquery_query_get_serialization_parameters(query);
            if (sxml_query_find_method(invocation, &explicit_method)) {
                params.serialization_method = explicit_method;
            }
            status = sxml_query_run_write(run, &(sxml_query_output){.result = result,
                                                                    .serialization_parameters = params,
                                                                    .error_record = &error_record});
        }
        sxml_sequence_release(result);
        sxml_xquery_query_destroy(query);
        break;
    }
    case SXML_PROGRAM_LANGUAGE_XSLT: {
        sxml_xslt_stylesheet *sheet = NULL;
        if (is_compiled) {
            status = sxml_xslt_stylesheet_load(
                allocator,
                &(sxml_program_load_request){.processor = run->processor, .image_bytes = payload},
                &sheet);
        } else {
            status = sxml_xslt_stylesheet_create(
                allocator,
                &(sxml_xslt_stylesheet_configuration){
                    .processor = run->processor,
                    .principal_module_source = SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT,
                    .principal_module_text = payload,
                    .source_name = entry_info.uri,
                    .error_record = &error_record},
                &sheet);
        }
        sxml_sequence result = {0};
        if (status == SXML_STATUS_OK) {
            status = sxml_xslt_stylesheet_transform(
                sheet,
                &(sxml_xslt_transformation_request){
                    .dynamic_context = {.variable_bindings = {.variable_bindings = run->bindings,
                                                              .variable_binding_count =
                                                                  run->parameter_count}},
                    .has_initial_match_selection = has_input_doc,
                    .initial_match_selection = has_input_doc ? sxml_sequence_from_item(input_doc)
                                                             : (sxml_sequence){0},
                    .error_record = &error_record},
                &result);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_query_run_write(
                run, &(sxml_query_output){.result = result,
                                          .serialization_parameters = serialization_parameters,
                                          .error_record = &error_record});
        }
        sxml_sequence_release(result);
        sxml_xslt_stylesheet_destroy(sheet);
        break;
    }
    case SXML_PROGRAM_LANGUAGE_SCHEMATRON: {
        if (!has_input_doc) {
            return sxml_cli_invocation_report_usage_error(
                invocation, SXML_TEXT("Schematron entrypoint requires an INPUT document"));
        }
        sxml_schematron *schematron = NULL;
        if (is_compiled) {
            status = sxml_schematron_load(
                allocator,
                &(sxml_program_load_request){.processor = run->processor, .image_bytes = payload},
                &schematron);
        } else {
            status = sxml_schematron_create(
                allocator,
                &(sxml_schematron_configuration){
                    .processor = run->processor,
                    .document_source = SXML_SCHEMATRON_DOCUMENT_SOURCE_TEXT,
                    .document_text = payload,
                    .document_uri = entry_info.uri,
                    .error_record = &error_record},
                &schematron);
        }
        sxml_schematron_outcome outcome = {0};
        if (status == SXML_STATUS_OK) {
            status = sxml_schematron_validate_node(
                schematron,
                &(sxml_schematron_validation_request){
                    .node = input_doc,
                    .svrl_output_stream = sxml_query_run_output_stream(run),
                    .error_record = &error_record},
                &outcome);
        }
        sxml_schematron_destroy(schematron);
        if (has_input_doc) {
            sxml_item_release(input_doc);
        }
        if (status != SXML_STATUS_OK) {
            return sxml_query_run_fail(run, &(sxml_query_failure){.source_name = entry_info.uri,
                                                                  .error_record = &error_record,
                                                                  .status = status});
        }
        return outcome.error_finding_count == 0U ? SXML_CLI_EXIT_SUCCESS
                                                 : SXML_CLI_EXIT_OPERATION_FAILED;
    }
    case SXML_PROGRAM_LANGUAGE_NONE:
        break;
    }

    if (has_input_doc) {
        sxml_item_release(input_doc);
    }
    if (status == SXML_STATUS_OK) {
        return SXML_CLI_EXIT_SUCCESS;
    }
    return sxml_query_run_fail(run, &(sxml_query_failure){.source_name = entry_info.uri,
                                                          .error_record = &error_record,
                                                          .status = status});
}

static sxml_cli_exit_code sxml_run_run_command(const sxml_cli_invocation *invocation) {
    sxml_byte_view bundle_path = {0};
    (void)sxml_cli_arguments_get_positional(invocation->arguments, 0U, &bundle_path);
    sxml_byte_view archive_bytes = {0};
    if (sxml_cli_file_reader_read(
            invocation->file_reader,
            &(sxml_cli_file_read_request){.allocator = invocation->allocator, .path = bundle_path},
            &archive_bytes) != SXML_STATUS_OK) {
        (void)run_report_error(invocation, bundle_path, SXML_TEXT("cannot read"));
        return SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
    }

    sxml_bundle *bundle = NULL;
    if (sxml_bundle_open(
            &(sxml_bundle_open_request){.allocator = invocation->allocator, .bytes = archive_bytes},
            &bundle) != SXML_STATUS_OK) {
        sxml_allocator_release(invocation->allocator, (void *)archive_bytes.bytes);
        return run_report_error(invocation, bundle_path, SXML_TEXT("invalid bundle"));
    }

    sxml_bundle_info info = {0};
    (void)sxml_bundle_get_info(bundle, &info);
    sxml_byte_view entry_uri = info.entrypoint_uri;
    sxml_byte_view entry_option = {0};
    if (run_find_option(invocation, SXML_TEXT("entry"), &entry_option)) {
        entry_uri = entry_option;
    }
    if (entry_uri.byte_count == 0U) {
        sxml_bundle_destroy(bundle);
        sxml_allocator_release(invocation->allocator, (void *)archive_bytes.bytes);
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("bundle has no entrypoint; pass --entry=URI"));
    }

    sxml_query_run run;
    memset(&run, 0, sizeof run);
    run.invocation = invocation;
    run.command_name = SXML_TEXT("run");
    run.parameter_binding = SXML_PARAMETER_BINDING_BIND;
    run.bundle = bundle;
    sxml_cli_exit_code exit_code = sxml_query_run_start(&run);
    if (exit_code == SXML_CLI_EXIT_SUCCESS) {
        exit_code = execute_bundle_entry(&run, bundle, entry_uri);
    }
    exit_code = sxml_query_run_finish(&run, exit_code);
    sxml_bundle_destroy(bundle);
    sxml_allocator_release(invocation->allocator, (void *)archive_bytes.bytes);
    return exit_code;
}

const sxml_cli_command sxml_run_command = {
    .name = SXML_BYTE_VIEW_INITIALIZER("run"),
    .summary = SXML_BYTE_VIEW_INITIALIZER(
        "Execute an entrypoint in an SXML application bundle (.fast)"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Opens a `.fast` SXML application bundle, mounts its entries as\n"
        "the processor's resource resolver, and runs the bundle's entrypoint\n"
        "(or --entry=URI) directly from precompiled `.sxmlc` bytecode\n"
        "without reparsing source files."),
    .options = sxml_run_options,
    .option_count = sizeof sxml_run_options / sizeof sxml_run_options[0],
    .positionals = sxml_run_positionals,
    .positional_count = sizeof sxml_run_positionals / sizeof sxml_run_positionals[0],
    .examples = {.texts = sxml_run_examples,
                 .text_count = sizeof sxml_run_examples / sizeof sxml_run_examples[0]},
    .run = sxml_run_run_command,
};
