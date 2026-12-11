/*
 * The entry point of the sxml program: turns argv into byte views, runs the
 * program table through the CLI framework and returns its exit code
 * (apps/sxml/README.md, "Exit codes"). Standard streams are reached only
 * through the platform layer (platform.h).
 */
#include <stdalign.h>
#include <stdint.h>

#include "cli_run.h"
#include "platform.h"
#include "program.h"
#include "sxml/memory.h"
#include "sxml/version.h"

/*
 * argv is an external boundary: NUL-terminated strings, converted once into
 * byte views. argv[0] is not used; the program calls itself "sxml" whatever
 * name it was started under.
 */
int main(int argument_count, char **arguments) {
    if (sxml_platform_prepare_streams() != SXML_STATUS_OK) {
        return SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
    }
    const sxml_allocator allocator = sxml_default_allocator();
    const size_t raw_view_count =
        argument_count > 1 ? (size_t)argument_count - 1 : 0;
    bool implicit_run = false;
    if (raw_view_count > 0) {
        const sxml_byte_view first_arg = sxml_byte_view_from_c_string(arguments[1]);
        const sxml_cli_command *found_command = NULL;
        if (first_arg.byte_count > 0 && first_arg.bytes[0] != '-' &&
            !sxml_cli_program_find_command(sxml_program(), first_arg, &found_command) &&
            sxml_platform_probe_bundle_file(first_arg) != 0U) {
            implicit_run = true;
        }
    }
    const size_t view_count = raw_view_count + (implicit_run ? 1U : 0U);
    sxml_byte_view *argument_views = NULL;
    if (view_count > 0) {
        size_t byte_count = 0;
        if (sxml_size_multiply(view_count, sizeof(sxml_byte_view),
                               &byte_count) != SXML_STATUS_OK) {
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        void *memory = NULL;
        if (sxml_allocator_allocate(
                allocator,
                (sxml_allocation_request){
                    .byte_count = byte_count,
                    .alignment = alignof(sxml_byte_view),
                },
                &memory) != SXML_STATUS_OK) {
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        argument_views = memory;
        size_t target_index = 0;
        if (implicit_run) {
            argument_views[target_index] = SXML_BYTE_VIEW_FROM_LITERAL("run");
            target_index += 1U;
        }
        for (size_t view_index = 0; view_index < raw_view_count; view_index += 1) {
            argument_views[target_index + view_index] =
                sxml_byte_view_from_c_string(arguments[view_index + 1]);
        }
    }
    /* PATH_MAX of Linux; a longer working directory is unknown. */
    uint8_t working_directory_bytes[4096];
    sxml_byte_view working_directory = {.bytes = NULL, .byte_count = 0};
    sxml_platform_read_working_directory(
        (sxml_memory_view){.bytes = working_directory_bytes,
                           .byte_count = sizeof(working_directory_bytes)},
        &working_directory);
    /* The files of --allow-file-access (D200); static, it is large. The
       null file system when the platform has none. */
    static sxml_platform_file_system_state file_system_state;
    sxml_file_system file_system = {.state = NULL, .operations = NULL};
    if (sxml_platform_file_system_initialize(
            &file_system_state,
            &(sxml_platform_file_system_configuration){
                .current_directory = {.bytes = NULL, .byte_count = 0},
                .temporary_directory = {.bytes = NULL, .byte_count = 0}},
            &file_system) != SXML_STATUS_OK) {
        file_system = (sxml_file_system){.state = NULL, .operations = NULL};
    }
    /* The files --output, --result-directory and --allow-put name. */
    static sxml_platform_file_writer_state file_writer_state;
    /* The libraries --code-language names (D288). */
    static sxml_platform_library_loader_state library_loader_state;
    sxml_cli_exit_code exit_code = sxml_cli_run(
        sxml_program(),
        &(sxml_cli_run_request){
            .argument_list = {.arguments = argument_views,
                              .argument_count = view_count},
            .standard_output = sxml_platform_standard_output(),
            .standard_error = sxml_platform_standard_error(),
            .allocator = allocator,
            .version_text = sxml_byte_view_from_c_string(sxml_version_text()),
            .file_reader = sxml_platform_file_reader(),
            .file_writer = sxml_platform_file_writer(&file_writer_state),
            .working_directory = working_directory,
            .file_system = file_system,
            .library_loader = sxml_platform_library_loader(&library_loader_state),
            .process_runner = sxml_platform_process_runner(),
        });
    sxml_allocator_release(allocator, argument_views);
    if (sxml_platform_flush_streams() != SXML_STATUS_OK &&
        (exit_code == SXML_CLI_EXIT_SUCCESS ||
         exit_code == SXML_CLI_EXIT_OPERATION_FAILED)) {
        exit_code = SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
    }
    return (int)exit_code;
}
