/*
 * The platform layer over ISO C stdio (platform.h). The only file in apps/
 * allowed to call stdio functions (tools/ast-grep/rules/
 * input-output-outside-platform-layer.yml).
 */
#if !defined(_WIN32) && !defined(_XOPEN_SOURCE)
#define _XOPEN_SOURCE 700 /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,readability-identifier-naming) */
#endif

#include "platform.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#if !defined(__wasi__)
#include <sys/wait.h>
#endif
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
#endif

sxml_status sxml_platform_prepare_streams(void) {
#if defined(_WIN32)
    /* The C runtime translates "\n" to "\r\n" in text mode; sxml writes
       bytes exactly as given, on every platform. */
    if (_setmode(_fileno(stdout), _O_BINARY) == -1 ||
        _setmode(_fileno(stderr), _O_BINARY) == -1) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
#endif
    return SXML_STATUS_OK;
}

static sxml_status sxml_platform_write_operation(void *state,
                                                 sxml_byte_view bytes) {
    FILE *file = state;
    const size_t written_byte_count =
        fwrite(bytes.bytes, 1, bytes.byte_count, file);
    return written_byte_count == bytes.byte_count
               ? SXML_STATUS_OK
               : SXML_STATUS_INPUT_OUTPUT_FAILED;
}

static const sxml_cli_output_stream_operations sxml_platform_file_operations = {
    .write = sxml_platform_write_operation,
};

sxml_cli_output_stream sxml_platform_standard_output(void) {
    return (sxml_cli_output_stream){
        .state = stdout,
        .operations = &sxml_platform_file_operations,
    };
}

sxml_cli_output_stream sxml_platform_standard_error(void) {
    return (sxml_cli_output_stream){
        .state = stderr,
        .operations = &sxml_platform_file_operations,
    };
}

sxml_status sxml_platform_flush_streams(void) {
    const bool output_failed = fflush(stdout) != 0 || ferror(stdout) != 0;
    const bool error_failed = fflush(stderr) != 0 || ferror(stderr) != 0;
    if (output_failed || error_failed) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    return SXML_STATUS_OK;
}

/* Reads all of file into memory from allocator, growing by doubling. */
static sxml_status sxml_platform_read_stream(FILE *file,
                                             sxml_allocator allocator,
                                             sxml_byte_view *contents) {
    size_t capacity = 0;
    size_t byte_count = 0;
    uint8_t *bytes = NULL;
    for (;;) {
        if (byte_count == capacity) {
            size_t grown_capacity = 0;
            sxml_status status = sxml_size_multiply(
                capacity == 0 ? 4096 : capacity, capacity == 0 ? 1 : 2,
                &grown_capacity);
            void *grown = NULL;
            if (status == SXML_STATUS_OK) {
                status = sxml_allocator_allocate(
                    allocator,
                    (sxml_allocation_request){.byte_count = grown_capacity,
                                              .alignment = 1},
                    &grown);
            }
            if (status != SXML_STATUS_OK) {
                sxml_allocator_release(allocator, bytes);
                return status;
            }
            if (byte_count != 0) {
                memcpy(grown, bytes, byte_count);
            }
            sxml_allocator_release(allocator, bytes);
            bytes = grown;
            capacity = grown_capacity;
        }
        const size_t requested_count = capacity - byte_count;
        const size_t read_count = fread(bytes + byte_count, 1, requested_count, file);
        byte_count += read_count;
        /* A short read is the end of the file or an error (ferror below):
           fread reads no more after either. */
        if (read_count < requested_count) {
            break;
        }
    }
    if (ferror(file) != 0) {
        sxml_allocator_release(allocator, bytes);
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    *contents = (sxml_byte_view){.bytes = bytes, .byte_count = byte_count};
    return SXML_STATUS_OK;
}

/* Opens the file at path in binary mode; NULL in *file when it cannot be
   opened. */
static sxml_status sxml_platform_open(const sxml_cli_file_read_request *request, FILE **file) {
    *file = NULL;
    /* fopen needs a NUL-terminated name; a name with a NUL byte names no
       file. */
    if (request->path.byte_count == 0 ||
        memchr(request->path.bytes, 0, request->path.byte_count) != NULL) {
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(
        request->allocator,
        (sxml_allocation_request){.byte_count = request->path.byte_count + 1,
                                  .alignment = alignof(char)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    char *name = memory;
    memcpy(name, request->path.bytes, request->path.byte_count);
    name[request->path.byte_count] = '\0';
    *file = fopen(name, "rb");
    sxml_allocator_release(request->allocator, memory);
    return SXML_STATUS_OK;
}

static sxml_status sxml_platform_read_file(
    void *state, const sxml_cli_file_read_request *request,
    sxml_byte_view *contents) {
    (void)state;
    if (sxml_byte_view_equals(request->path, SXML_BYTE_VIEW_FROM_LITERAL("-"))) {
        return sxml_platform_read_stream(stdin, request->allocator, contents);
    }
    FILE *file = NULL;
    sxml_status status = sxml_platform_open(request, &file);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (file == NULL) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    status = sxml_platform_read_stream(file, request->allocator, contents);
    if (fclose(file) != 0 && status == SXML_STATUS_OK) {
        sxml_allocator_release(request->allocator, (void *)contents->bytes);
        status = SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    return status;
}

/* An open file read a part at a time (D233): the byte reader's state. */
typedef struct sxml_platform_file_stream {
    FILE *file;
    sxml_allocator allocator;
} sxml_platform_file_stream;

static sxml_status sxml_platform_read_part(void *state, sxml_memory_view buffer,
                                           sxml_byte_reading *reading) {
    sxml_platform_file_stream *stream = state;
    const size_t read_count = fread(buffer.bytes, 1, buffer.byte_count, stream->file);
    if (read_count < buffer.byte_count && ferror(stream->file) != 0) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    reading->byte_count = read_count;
    reading->is_end = feof(stream->file) != 0;
    return SXML_STATUS_OK;
}

static const sxml_byte_reader_operations sxml_platform_part_reader_operations = {
    .read = sxml_platform_read_part,
};

static sxml_status sxml_platform_open_file(void *state,
                                           const sxml_cli_file_read_request *request,
                                           sxml_byte_reader *byte_reader) {
    (void)state;
    if (sxml_byte_view_equals(request->path, SXML_BYTE_VIEW_FROM_LITERAL("-"))) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        request->allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_platform_file_stream),
                                  .alignment = alignof(sxml_platform_file_stream)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    FILE *file = NULL;
    status = sxml_platform_open(request, &file);
    if (status != SXML_STATUS_OK || file == NULL) {
        sxml_allocator_release(request->allocator, memory);
        return status != SXML_STATUS_OK ? status : SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    sxml_platform_file_stream *opened = memory;
    *opened = (sxml_platform_file_stream){.file = file, .allocator = request->allocator};
    *byte_reader = (sxml_byte_reader){.state = opened,
                                      .operations = &sxml_platform_part_reader_operations};
    return SXML_STATUS_OK;
}

static void sxml_platform_close_file(void *state, sxml_byte_reader byte_reader) {
    (void)state;
    sxml_platform_file_stream *opened = byte_reader.state;
    if (opened == NULL) {
        return;
    }
    (void)fclose(opened->file);
    sxml_allocator_release(opened->allocator, opened);
}

static const sxml_cli_file_reader_operations sxml_platform_file_reader_operations = {
    .read_file = sxml_platform_read_file,
    .open_file = sxml_platform_open_file,
    .close_file = sxml_platform_close_file,
};

sxml_cli_file_reader sxml_platform_file_reader(void) {
    return (sxml_cli_file_reader){
        .state = NULL,
        .operations = &sxml_platform_file_reader_operations,
    };
}

void sxml_platform_read_working_directory(sxml_memory_view memory, sxml_byte_view *path) {
    *path = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    if (memory.bytes == NULL || memory.byte_count < 2 || memory.byte_count > (size_t)INT32_MAX) {
        return;
    }
    char *text = (char *)memory.bytes;
#if defined(_WIN32)
    if (_getcwd(text, (int)memory.byte_count) == NULL) {
        return;
    }
#else
    if (getcwd(text, memory.byte_count) == NULL) {
        return;
    }
#endif
    size_t byte_count = strlen(text);
    for (size_t byte_index = 0; byte_index < byte_count; byte_index += 1) {
        if (text[byte_index] == '\\') {
            text[byte_index] = '/';
        }
    }
    *path = (sxml_byte_view){.bytes = memory.bytes, .byte_count = byte_count};
}

uint32_t sxml_platform_probe_bundle_file(sxml_byte_view path) {
    if (path.byte_count == 0U || path.byte_count >= SXML_PLATFORM_PATH_CAPACITY) {
        return 0U;
    }
    char path_text[SXML_PLATFORM_PATH_CAPACITY];
    memcpy(path_text, path.bytes, path.byte_count);
    path_text[path.byte_count] = '\0';
#if !defined(_WIN32)
    struct stat file_stat;
    if (stat(path_text, &file_stat) != 0 || !S_ISREG(file_stat.st_mode)) {
        return 0U;
    }
#endif
    FILE *file = fopen(path_text, "rb");
    if (file == NULL) {
        return 0U;
    }
    uint8_t header[16];
    const size_t read_count = fread(header, 1U, sizeof header, file);
    (void)fclose(file);
    if (read_count >= 2U && header[0] == '#' && header[1] == '!') {
        return 1U;
    }
    if (read_count >= 2U && header[0] == 0x1FU && header[1] == 0x8BU) {
        return 1U;
    }
    static const char manifest_prefix[9] = "fast.xml";
    if (read_count >= 9U && memcmp(header, manifest_prefix, 9U) == 0) {
        return 1U;
    }
    return 0U;
}

uint32_t sxml_platform_environment_flag(sxml_byte_view name) {
    if (name.byte_count == 0U || name.byte_count >= 256U) {
        return 0U;
    }
    char name_text[256];
    memcpy(name_text, name.bytes, name.byte_count);
    name_text[name.byte_count] = '\0';
    const char *value = getenv(name_text);
    if (value == NULL || value[0] == '\0') {
        return 0U;
    }
    if (value[0] == '0' && value[1] == '\0') {
        return 0U;
    }
    return 1U;
}

sxml_status sxml_platform_make_executable(sxml_byte_view path) {
    if (path.byte_count == 0U || path.byte_count >= SXML_PLATFORM_PATH_CAPACITY) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    char path_text[SXML_PLATFORM_PATH_CAPACITY];
    memcpy(path_text, path.bytes, path.byte_count);
    path_text[path.byte_count] = '\0';
#if !defined(_WIN32) && !defined(__wasi__)
    if (chmod(path_text, 0755) != 0) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
#endif
    return SXML_STATUS_OK;
}

sxml_status sxml_platform_remove_file(sxml_byte_view path) {
    if (path.byte_count == 0U || path.byte_count >= SXML_PLATFORM_PATH_CAPACITY) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    char path_text[SXML_PLATFORM_PATH_CAPACITY];
    memcpy(path_text, path.bytes, path.byte_count);
    path_text[path.byte_count] = '\0';
    return remove(path_text) == 0 ? SXML_STATUS_OK : SXML_STATUS_INPUT_OUTPUT_FAILED;
}

static sxml_status sxml_platform_op_make_executable(void *state, sxml_byte_view path) {
    (void)state;
    return sxml_platform_make_executable(path);
}

static sxml_status sxml_platform_op_remove_file(void *state, sxml_byte_view path) {
    (void)state;
    return sxml_platform_remove_file(path);
}

static sxml_status sxml_platform_op_read_environment(void *state,
                                                     sxml_cli_environment_read *request) {
    (void)state;
    request->value = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    if (request->name.byte_count == 0U || request->name.byte_count >= 256U) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    char name_text[256];
    memcpy(name_text, request->name.bytes, request->name.byte_count);
    name_text[request->name.byte_count] = '\0';
    const char *found = getenv(name_text);
    if (found == NULL || found[0] == '\0') {
        return SXML_STATUS_OK;
    }
    const size_t length = strlen(found);
    if (length > request->memory.byte_count) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    memcpy(request->memory.bytes, found, length);
    request->value = (sxml_byte_view){.bytes = request->memory.bytes, .byte_count = length};
    return SXML_STATUS_OK;
}

static void sxml_platform_op_executable_directory(void *state, sxml_memory_view memory,
                                                  sxml_byte_view *path) {
    (void)state;
    *path = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    if (memory.byte_count < 2U) {
        return;
    }
    size_t length = 0U;
#if defined(__linux__)
    const ssize_t resolved = readlink("/proc/self/exe", (char *)memory.bytes, memory.byte_count - 1U);
    /* readlink writes at most the size it is given. */
    if (resolved <= 0 || (size_t)resolved >= memory.byte_count) {
        return;
    }
    length = (size_t)resolved;
#elif defined(__APPLE__)
    uint32_t capacity = (uint32_t)memory.byte_count;
    if (_NSGetExecutablePath((char *)memory.bytes, &capacity) != 0) {
        return;
    }
    length = strlen((const char *)memory.bytes);
#else
    (void)memory;
    return;
#endif
    /* The directory: up to the last '/'. */
    size_t directory_length = 0U;
    for (size_t byte_index = 0U; byte_index < length; byte_index += 1U) {
        if (memory.bytes[byte_index] == '/') {
            directory_length = byte_index + 1U;
        }
    }
    length = directory_length;
    if (length > 1U) {
        length -= 1U;
    }
    *path = (sxml_byte_view){.bytes = memory.bytes, .byte_count = length};
}

enum {
    SXML_PLATFORM_MAX_PROCESS_ARGS = 64U,
    SXML_PLATFORM_PROCESS_POOL_BYTES = 16384U,
};

static sxml_status sxml_platform_op_run_process(void *state,
                                                const sxml_cli_process_request *request,
                                                int *exit_code) {
    (void)state;
    *exit_code = -1;
#if defined(_WIN32) || defined(__wasi__)
    (void)request;
    return SXML_STATUS_UNSUPPORTED_FEATURE;
#else
    if (request == NULL || request->argument_count == 0U ||
        request->argument_count >= SXML_PLATFORM_MAX_PROCESS_ARGS) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    char argument_pool[SXML_PLATFORM_PROCESS_POOL_BYTES];
    char *argv_pointers[SXML_PLATFORM_MAX_PROCESS_ARGS + 1U];
    size_t pool_offset = 0U;
    for (size_t index = 0U; index < request->argument_count; index += 1U) {
        const sxml_byte_view arg = request->arguments[index];
        if (arg.byte_count + 1U > sizeof(argument_pool) - pool_offset) {
            return SXML_STATUS_LIMIT_EXCEEDED;
        }
        argv_pointers[index] = argument_pool + pool_offset;
        if (arg.byte_count > 0U) {
            memcpy(argument_pool + pool_offset, arg.bytes, arg.byte_count);
        }
        argument_pool[pool_offset + arg.byte_count] = '\0';
        pool_offset += arg.byte_count + 1U;
    }
    argv_pointers[request->argument_count] = NULL;
    (void)fflush(stdout);
    (void)fflush(stderr);
    const pid_t child = fork();
    if (child < 0) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    if (child == 0) {
        (void)execvp(argv_pointers[0], argv_pointers);
        _exit(127);
    }
    int wait_status = 0;
    if (waitpid(child, &wait_status, 0) < 0) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    if (WIFEXITED(wait_status)) {
        *exit_code = WEXITSTATUS(wait_status);
    } else {
        *exit_code = 1;
    }
    return SXML_STATUS_OK;
#endif
}

static const sxml_cli_process_runner_operations sxml_platform_process_runner_operations = {
    .make_executable = sxml_platform_op_make_executable,
    .remove_file = sxml_platform_op_remove_file,
    .read_environment = sxml_platform_op_read_environment,
    .executable_directory = sxml_platform_op_executable_directory,
    .run_process = sxml_platform_op_run_process,
};

sxml_cli_process_runner sxml_platform_process_runner(void) {
    return (sxml_cli_process_runner){
        .state = NULL,
        .operations = &sxml_platform_process_runner_operations,
    };
}
