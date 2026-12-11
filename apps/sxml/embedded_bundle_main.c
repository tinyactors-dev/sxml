/*
 * Full-SXML standalone executable entry point (`--embed-sxml`, docs/BUNDLES.md).
 * Linked into `libsxml_full.a` so a generated `--format=c-app --embed-sxml`
 * program is ~20 lines of C and carries both the embedded `.fast` application
 * and the complete SXML compiler/CLI (`SXML_BE_SXML=1`).
 */
#include "sxml_embedded_app.h"

#include <stdalign.h>
#include <stdint.h>
#include <string.h>

#include "cli_run.h"
#include "platform.h"
#include "program.h"
#include "sxml/memory.h"
#include "sxml/version.h"

static const sxml_byte_view sxml_embedded_bundle_sentinel =
    SXML_BYTE_VIEW_INITIALIZER("@sxml-embedded-bundle");

typedef struct sxml_embedded_reader_state {
    sxml_byte_view bundle_bytes;
    sxml_cli_file_reader fallback;
} sxml_embedded_reader_state;

static bool sxml_embedded_views_equal(sxml_byte_view left, sxml_byte_view right) {
    return left.byte_count == right.byte_count &&
           (left.byte_count == 0U || memcmp(left.bytes, right.bytes, left.byte_count) == 0);
}

static sxml_status sxml_embedded_read_file(void *raw_state,
                                           const sxml_cli_file_read_request *request,
                                           sxml_byte_view *contents) {
    const sxml_embedded_reader_state *state = raw_state;
    if (sxml_embedded_views_equal(request->path, sxml_embedded_bundle_sentinel)) {
        void *copy = NULL;
        if (state->bundle_bytes.byte_count > 0U) {
            const sxml_status status = sxml_allocator_allocate(
                request->allocator,
                (sxml_allocation_request){.byte_count = state->bundle_bytes.byte_count,
                                          .alignment = 1U},
                &copy);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            memcpy(copy, state->bundle_bytes.bytes, state->bundle_bytes.byte_count);
        }
        *contents = (sxml_byte_view){.bytes = copy, .byte_count = state->bundle_bytes.byte_count};
        return SXML_STATUS_OK;
    }
    return state->fallback.operations->read_file(state->fallback.state, request, contents);
}

static sxml_status sxml_embedded_open_file(void *raw_state,
                                           const sxml_cli_file_read_request *request,
                                           sxml_byte_reader *reader) {
    const sxml_embedded_reader_state *state = raw_state;
    return state->fallback.operations->open_file(state->fallback.state, request, reader);
}

static void sxml_embedded_close_file(void *raw_state, sxml_byte_reader reader) {
    const sxml_embedded_reader_state *state = raw_state;
    state->fallback.operations->close_file(state->fallback.state, reader);
}

static const sxml_cli_file_reader_operations sxml_embedded_reader_operations = {
    .read_file = sxml_embedded_read_file,
    .open_file = sxml_embedded_open_file,
    .close_file = sxml_embedded_close_file,
};

int sxml_embedded_bundle_main(const sxml_embedded_bundle_app *app) {
    if (app == NULL) {
        return (int)SXML_CLI_EXIT_INTERNAL_ERROR;
    }
    if (sxml_platform_prepare_streams() != SXML_STATUS_OK) {
        return (int)SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
    }
    const sxml_allocator allocator = sxml_default_allocator();
    const bool be_sxml =
        sxml_platform_environment_flag(SXML_BYTE_VIEW_FROM_LITERAL("SXML_BE_SXML")) != 0U;
    const size_t raw_count = app->argument_count > 1 ? (size_t)app->argument_count - 1U : 0U;
    const size_t prefix_count = be_sxml ? 0U : 2U;
    const size_t view_count = prefix_count + raw_count;

    sxml_byte_view *argument_views = NULL;
    if (view_count > 0U) {
        size_t byte_count = 0U;
        if (sxml_size_multiply(view_count, sizeof(sxml_byte_view), &byte_count) != SXML_STATUS_OK) {
            return (int)SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        void *memory = NULL;
        if (sxml_allocator_allocate(
                allocator,
                (sxml_allocation_request){.byte_count = byte_count,
                                          .alignment = alignof(sxml_byte_view)},
                &memory) != SXML_STATUS_OK) {
            return (int)SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        argument_views = memory;
        if (!be_sxml) {
            argument_views[0] = SXML_BYTE_VIEW_FROM_LITERAL("run");
            argument_views[1] = sxml_embedded_bundle_sentinel;
        }
        for (size_t index = 0U; index < raw_count; index += 1U) {
            argument_views[prefix_count + index] =
                sxml_byte_view_from_c_string(app->arguments[index + 1U]);
        }
    }

    uint8_t working_directory_bytes[4096];
    sxml_byte_view working_directory = {.bytes = NULL, .byte_count = 0U};
    sxml_platform_read_working_directory(
        (sxml_memory_view){.bytes = working_directory_bytes,
                           .byte_count = sizeof(working_directory_bytes)},
        &working_directory);

    static sxml_platform_file_system_state file_system_state;
    sxml_file_system file_system = {.state = NULL, .operations = NULL};
    if (sxml_platform_file_system_initialize(
            &file_system_state,
            &(sxml_platform_file_system_configuration){
                .current_directory = {.bytes = NULL, .byte_count = 0U},
                .temporary_directory = {.bytes = NULL, .byte_count = 0U}},
            &file_system) != SXML_STATUS_OK) {
        file_system = (sxml_file_system){.state = NULL, .operations = NULL};
    }

    static sxml_platform_file_writer_state file_writer_state;
    static sxml_platform_library_loader_state library_loader_state;
    sxml_embedded_reader_state embedded_reader_state = {
        .bundle_bytes = app->bundle_bytes,
        .fallback = sxml_platform_file_reader(),
    };
    const sxml_cli_file_reader active_reader =
        be_sxml ? sxml_platform_file_reader()
                : (sxml_cli_file_reader){.state = &embedded_reader_state,
                                         .operations = &sxml_embedded_reader_operations};

    sxml_cli_exit_code exit_code = sxml_cli_run(
        sxml_program(),
        &(sxml_cli_run_request){
            .argument_list = {.arguments = argument_views, .argument_count = view_count},
            .standard_output = sxml_platform_standard_output(),
            .standard_error = sxml_platform_standard_error(),
            .allocator = allocator,
            .version_text = sxml_byte_view_from_c_string(sxml_version_text()),
            .file_reader = active_reader,
            .file_writer = sxml_platform_file_writer(&file_writer_state),
            .working_directory = working_directory,
            .file_system = file_system,
            .library_loader = sxml_platform_library_loader(&library_loader_state),
            .process_runner = sxml_platform_process_runner(),
        });
    sxml_allocator_release(allocator, argument_views);
    if (sxml_platform_flush_streams() != SXML_STATUS_OK &&
        (exit_code == SXML_CLI_EXIT_SUCCESS || exit_code == SXML_CLI_EXIT_OPERATION_FAILED)) {
        exit_code = SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
    }
    return (int)exit_code;
}
