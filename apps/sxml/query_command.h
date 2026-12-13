#pragma once

#include "cli_command.h"
#include "code_languages.h"
#include "sxml/bundle.h"
#include "sxml/exi.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "sxml/status.h"
#include "sxml/view.h"
#include "sxml/xdm.h"
#include "sxml/xpath.h"

#include <stdbool.h>
#include <stdint.h>

/*
 * What the query commands, sxml xpath and sxml xquery, share
 * (apps/sxml/README.md): a processor whose resource resolver reads local
 * files only, the --param and --context-item options, the --method
 * choices, the report of a query error and its exit code, and writing a
 * result to standard output. Public API only.
 */

/* The values of --method: the Serialization 4.0 methods sxml writes. */
enum { SXML_QUERY_METHOD_COUNT = 7 };
extern const sxml_byte_view sxml_query_methods[SXML_QUERY_METHOD_COUNT];

/*
 * The --allow-file-access option of sxml xpath and sxml xquery (D184,
 * D200): the query may call the EXPath File functions, which read and
 * write the platform's files. Without it they are absent (XPST0017).
 */
#define SXML_QUERY_FILE_ACCESS_OPTION                                          \
    {                                                                          \
        .long_name = SXML_BYTE_VIEW_INITIALIZER("allow-file-access"),          \
        .short_name = 0, .value_kind = SXML_CLI_VALUE_KIND_NONE,               \
        .value_name = {.bytes = NULL, .byte_count = 0},                        \
        .choices = {.texts = NULL, .text_count = 0},                           \
        .default_value = {.bytes = NULL, .byte_count = 0},                     \
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,                          \
        .summary = SXML_BYTE_VIEW_INITIALIZER(                                 \
            "Let the query read and write files (EXPath File functions)"),     \
    }

/*
 * The --output and --force options of the commands that write a result
 * (docs/CLI.md, "No hidden side effects"): --output=FILE (-o FILE) writes
 * the result to FILE instead of standard output, only when the command
 * succeeds, and never over an existing file unless --force is given.
 */
#define SXML_QUERY_OUTPUT_OPTION                                               \
    {                                                                          \
        .long_name = SXML_BYTE_VIEW_INITIALIZER("output"), .short_name = 'o',  \
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,                                \
        .value_name = SXML_BYTE_VIEW_INITIALIZER("FILE"),                      \
        .choices = {.texts = NULL, .text_count = 0},                           \
        .default_value = {.bytes = NULL, .byte_count = 0},                     \
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,                          \
        .summary = SXML_BYTE_VIEW_INITIALIZER(                                 \
            "Write the result to FILE instead of standard output"),            \
    }

#define SXML_QUERY_FORCE_OPTION                                                \
    {                                                                          \
        .long_name = SXML_BYTE_VIEW_INITIALIZER("force"), .short_name = 0,     \
        .value_kind = SXML_CLI_VALUE_KIND_NONE,                                \
        .value_name = {.bytes = NULL, .byte_count = 0},                        \
        .choices = {.texts = NULL, .text_count = 0},                           \
        .default_value = {.bytes = NULL, .byte_count = 0},                     \
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,                          \
        .summary = SXML_BYTE_VIEW_INITIALIZER(                                 \
            "Replace files that exist instead of refusing"),                   \
    }

/* The values of --locations (D313, D318): which parsed documents keep
   the source location of each node, sxml_source_location_policy. */
enum { SXML_QUERY_LOCATION_POLICY_COUNT = 3 };
extern const sxml_byte_view sxml_query_location_policies[SXML_QUERY_LOCATION_POLICY_COUNT];

/*
 * The --locations option of sxml xpath, sxml xquery and sxml transform:
 * automatic (the default) keeps the locations of the documents a program
 * reads when it can ask for them (fn:location), always keeps them, never
 * keeps none.
 */
#define SXML_QUERY_LOCATIONS_OPTION                                            \
    {                                                                          \
        .long_name = SXML_BYTE_VIEW_INITIALIZER("locations"), .short_name = 0, \
        .value_kind = SXML_CLI_VALUE_KIND_CHOICE,                              \
        .value_name = SXML_BYTE_VIEW_INITIALIZER("WHEN"),                      \
        .choices = {.texts = sxml_query_location_policies,                     \
                    .text_count = SXML_QUERY_LOCATION_POLICY_COUNT},           \
        .default_value = SXML_BYTE_VIEW_INITIALIZER("automatic"),              \
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,                          \
        .summary = SXML_BYTE_VIEW_INITIALIZER(                                 \
            "Keep the line and column of input nodes, for fn:location"),       \
    }

/* The values of --alignment, --input-format and the names --preserve
   lists (query_exi.c; D333). */
enum { SXML_QUERY_EXI_ALIGNMENT_COUNT = 4, SXML_QUERY_INPUT_FORMAT_COUNT = 2 };
extern const sxml_byte_view sxml_query_exi_alignments[SXML_QUERY_EXI_ALIGNMENT_COUNT];
extern const sxml_byte_view sxml_query_input_formats[SXML_QUERY_INPUT_FORMAT_COUNT];

/* A flag of a command's table, given at most once. */
#define SXML_QUERY_FLAG_OPTION(name, text)                                     \
    {                                                                          \
        .long_name = SXML_BYTE_VIEW_INITIALIZER(name), .short_name = 0,        \
        .value_kind = SXML_CLI_VALUE_KIND_NONE,                                \
        .value_name = {.bytes = NULL, .byte_count = 0},                        \
        .choices = {.texts = NULL, .text_count = 0},                           \
        .default_value = {.bytes = NULL, .byte_count = 0},                     \
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,                          \
        .summary = SXML_BYTE_VIEW_INITIALIZER(text),                           \
    }

/* An option of a command's table with a text value and no default, given
   at most once. */
#define SXML_QUERY_TEXT_OPTION(name, placeholder, text)                        \
    {                                                                          \
        .long_name = SXML_BYTE_VIEW_INITIALIZER(name), .short_name = 0,        \
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,                                \
        .value_name = SXML_BYTE_VIEW_INITIALIZER(placeholder),                 \
        .choices = {.texts = NULL, .text_count = 0},                           \
        .default_value = {.bytes = NULL, .byte_count = 0},                     \
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,                          \
        .summary = SXML_BYTE_VIEW_INITIALIZER(text),                           \
    }

/*
 * The EXI options of sxml encode, sxml decode and --input-format=exi
 * (EXI 1.0, section 5.4; apps/sxml/README.md, "EXI options"): the
 * stream's options when its header carries none, and the schema of its
 * schema-informed grammars. Read by sxml_query_run_start into
 * run->exi_options and run->exi_schema.
 */
#define SXML_QUERY_EXI_OPTIONS                                                 \
    {                                                                          \
        .long_name = SXML_BYTE_VIEW_INITIALIZER("alignment"), .short_name = 0, \
        .value_kind = SXML_CLI_VALUE_KIND_CHOICE,                              \
        .value_name = SXML_BYTE_VIEW_INITIALIZER("ALIGNMENT"),                 \
        .choices = {.texts = sxml_query_exi_alignments,                        \
                    .text_count = SXML_QUERY_EXI_ALIGNMENT_COUNT},             \
        .default_value = SXML_BYTE_VIEW_INITIALIZER("bit-packed"),             \
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,                          \
        .summary = SXML_BYTE_VIEW_INITIALIZER("EXI alignment of the stream"),  \
    },                                                                         \
        SXML_QUERY_TEXT_OPTION("preserve", "LIST",                             \
                               "EXI fidelity: comments,pis,dtd,prefixes,"      \
                               "lexical-values"),                              \
        SXML_QUERY_FLAG_OPTION("fragment",                                     \
                               "The EXI stream is a fragment, not a document"), \
        SXML_QUERY_FLAG_OPTION("strict", "Strict schema-informed EXI grammars"), \
        SXML_QUERY_FLAG_OPTION("self-contained",                               \
                               "The EXI stream may hold self-contained elements"), \
        SXML_QUERY_TEXT_OPTION("block-size", "N",                              \
                               "EXI values per compression block"),            \
        SXML_QUERY_TEXT_OPTION("value-max-length", "N",                        \
                               "Longest EXI value kept in the string table"),  \
        SXML_QUERY_TEXT_OPTION("value-partition-capacity", "N",                \
                               "Most EXI values in the string table"),         \
        SXML_QUERY_TEXT_OPTION("schema", "FILE",                               \
                               "XSD of the stream's schema-informed grammars")

/* --input-format=xml|exi of sxml xpath, sxml xquery and sxml transform:
   the input document (--context-item, INPUT) is XML text or an EXI
   stream, read with the EXI options. */
#define SXML_QUERY_INPUT_FORMAT_OPTION                                         \
    {                                                                          \
        .long_name = SXML_BYTE_VIEW_INITIALIZER("input-format"),               \
        .short_name = 0, .value_kind = SXML_CLI_VALUE_KIND_CHOICE,             \
        .value_name = SXML_BYTE_VIEW_INITIALIZER("FORMAT"),                    \
        .choices = {.texts = sxml_query_input_formats,                         \
                    .text_count = SXML_QUERY_INPUT_FORMAT_COUNT},              \
        .default_value = SXML_BYTE_VIEW_INITIALIZER("xml"),                    \
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,                          \
        .summary = SXML_BYTE_VIEW_INITIALIZER(                                 \
            "Format of the input document: xml or exi"),                       \
    },                                                                         \
        SXML_QUERY_EXI_OPTIONS

/* What --param does with $NAME. */
typedef enum sxml_parameter_binding {
    /* Declared in the static context and bound (XPath: the expression has
       no prolog to declare it in). */
    SXML_PARAMETER_BINDING_DECLARE,
    /* Only bound: the query declares it external (XQuery 4.0, 5.16). */
    SXML_PARAMETER_BINDING_BIND,
    /* The command has neither --param nor --context-item (sxml
       serialize). */
    SXML_PARAMETER_BINDING_NONE,
} sxml_parameter_binding;

/*
 * The --collection option of sxml xpath, sxml xquery and sxml transform
 * (D298): the default collection, a directory with the parameters of a
 * collection URI after "?".
 */
#define SXML_QUERY_COLLECTION_OPTION                                           \
    {                                                                          \
        .long_name = SXML_BYTE_VIEW_INITIALIZER("collection"),                 \
        .short_name = 0, .value_kind = SXML_CLI_VALUE_KIND_TEXT,               \
        .value_name = SXML_BYTE_VIEW_INITIALIZER("DIR"),                       \
        .choices = {.texts = NULL, .text_count = 0},                           \
        .default_value = {.bytes = NULL, .byte_count = 0},                     \
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,                          \
        .summary = SXML_BYTE_VIEW_INITIALIZER(                                 \
            "Directory whose XML files are the default collection"),           \
    }

/* What a collection URI asks for (glossary directory_collection; D298):
   file://DIRECTORY?select=PATTERN&recurse=yes|no&on-error=fail|ignore. */
typedef struct sxml_query_collection_query {
    /* The URI before "?"; after sxml_query_resolve_collection normalizes
       it, owned and ending with "/". */
    sxml_byte_view directory_uri;
    /* The directory's path, borrowed from directory_uri. */
    sxml_byte_view directory_path;
    /* The names of the files in it: "*" any characters, "?" one; "*.xml"
       when not given. Borrowed from the URI. */
    sxml_byte_view select;
    bool has_select;
    /* recurse=yes: the files of the subdirectories too. */
    bool recurses;
    /* on-error=ignore: a file that is not well-formed is left out, instead
       of making the collection unavailable (FODC0002). */
    bool ignores_errors;
    /* Why the URI names no collection, static text; empty when it does. */
    sxml_byte_view refusal;
} sxml_query_collection_query;

/* Reads a collection URI into *query (refusal set when it is not one:
   not file://, a fragment, an unknown parameter). Borrows from uri. */
void sxml_query_read_collection_uri(sxml_byte_view uri, sxml_query_collection_query *query);

/* The resolver's state. */
typedef struct sxml_query_file_resolver {
    const sxml_cli_invocation *invocation;
    /* The --collection URI, owned by the run; empty without the option. */
    sxml_byte_view default_collection_uri;
} sxml_query_file_resolver;

/*
 * Answers a COLLECTION or URI_COLLECTION request (query_collection.c):
 * the documents or URIs of the files of the directory the URI names, in
 * the order of their paths, or NONE with a description. Returns the
 * allocator's and the processor's failures.
 */
SXML_NODISCARD sxml_status sxml_query_resolve_collection(sxml_query_file_resolver *resolver,
                                                         const sxml_resource_request *request,
                                                         sxml_resource *resource);

/* Writes to *uri the file URI of a file named on the command line, the
   base URI its relative references resolve against (RFC 3986, section
   5.2): file://PATH for an absolute PATH; for a relative one, file:// with
   the working directory before it, so that "../" leaves the file's
   directory as it should; file:PATH when the working directory is
   unknown. *uri is owned: release its bytes through the invocation's
   allocator. Returns the allocator's failures. */
SXML_NODISCARD sxml_status sxml_query_make_file_uri(const sxml_cli_invocation *invocation,
                                                    sxml_byte_view path, sxml_byte_view *uri);

/* The file a URI names, for messages: for a URI that
   sxml_query_make_file_uri gave, or one resolved against it, its path
   without the scheme, relative to the working directory when it is
   inside it; another URI unchanged. Borrowed from uri. */
sxml_byte_view sxml_query_file_of_uri(const sxml_cli_invocation *invocation, sxml_byte_view uri);

/* A file the run writes (--output, a result document, an fn:put): its
   bytes go to a temporary file, which becomes the file only when the
   command succeeds (sxml_query_run_finish). */
typedef struct sxml_query_file {
    sxml_cli_file_write write;
    /* The path as the user or the URI gave it, owned. */
    sxml_byte_view path;
} sxml_query_file;

/* Percent-decodes the path part text of a file URI into allocator memory
   (release *path's bytes through the invocation's allocator). Returns
   SXML_STATUS_INVALID_ARGUMENT for a query, a fragment, a backslash, a
   malformed escape or one that decodes to NUL, "/" or "\\". */
SXML_NODISCARD sxml_status sxml_query_decode_uri_path(const sxml_cli_invocation *invocation,
                                                      sxml_byte_view text, sxml_byte_view *path);

/* Writes to *normalized, owned, the file:// URI of a directory with its
   dot segments and empty parts removed (RFC 3986, 5.2.4) and a final "/".
   SXML_STATUS_INVALID_ARGUMENT for a URI that is not file://. */
SXML_NODISCARD sxml_status sxml_query_normalize_directory_uri(
    const sxml_cli_invocation *invocation, sxml_byte_view uri, sxml_byte_view *normalized);

/* The library's output stream over *stream, which must outlive it. */
sxml_output_stream sxml_query_library_stream(const sxml_cli_output_stream *stream);

/* One run of a query command. Set invocation, command_name and
   parameter_binding, zero the rest, then call sxml_query_run_start. */
typedef struct sxml_query_run {
    const sxml_cli_invocation *invocation;
    /* "xpath" or "xquery", for messages. */
    sxml_byte_view command_name;
    sxml_parameter_binding parameter_binding;
    const sxml_bundle *bundle;
    sxml_bundle_resolver *bundle_resolver;
    sxml_query_file_resolver resolver;
    sxml_processor *processor;
    /* One per --param, in allocator memory. */
    sxml_variable_declaration *declarations;
    sxml_variable_binding *bindings;
    size_t parameter_count;
    sxml_item context_item;
    /* The file: prefix the run binds when the processor has no EXPath
       File (sxml_optional_feature_get_namespace_bindings); the processor
       binds the prefixes of the features it has. */
    sxml_namespace_binding feature_namespaces[16];
    size_t feature_namespace_count;
    /* The working directory's file URI, file:///DIRECTORY/, owned; empty
       when the working directory is unknown (packet 7.10b). */
    sxml_byte_view static_base_uri;
    /* Where the result goes: standard output, or output_writer over the
       file --output names (output_path, borrowed; empty without it). */
    sxml_cli_writer *result_writer;
    sxml_cli_writer output_writer;
    sxml_byte_view output_path;
    /* Standard error as the library's stream, for the processor's trace
       sink (fn:trace, fn:message): sxml_query_run_trace_sink. */
    sxml_output_stream trace_stream;
    /* The files being written, in allocator memory. */
    sxml_query_file *files;
    size_t file_count;
    size_t file_capacity;
    /* The languages --code-language loaded (D288), which the processor
       uses; released after it. */
    sxml_code_language_list code_languages;
    /* The EXI options, for a command with SXML_QUERY_EXI_OPTIONS. */
    sxml_exi_options exi_options;
    /* The --schema of the EXI options, compiled; NULL without it. */
    sxml_schema *exi_schema;
    /* Fallback output file path when --output is not passed on the CLI
       (used by `sxml bundle SOURCE` to write <name>.fast or <name>.c). */
    sxml_byte_view default_output_path;
    /* Whether context_item holds the context item. The flags come last,
       together, so that no field needs padding. */
    bool has_context_item;
    /* --force: files that exist may be replaced. */
    bool replaces_existing;
    /* Documents are read as EXI streams (sxml decode, --input-format=exi)
       instead of XML text. */
    bool reads_exi;
    /* When true, sxml_query_run_start leaves --output untouched (used by
       `sxml bundle --format=exe`, which passes --output to the C compiler). */
    bool skip_output_option;
} sxml_query_run;

/* Makes the processor (with --locations), reads --output and --force
   (and begins writing the --output file), and reads --param (unless
   parameter_binding is NONE). Returns SXML_CLI_EXIT_SUCCESS to go on;
   otherwise the diagnostic is written. Call sxml_query_run_finish in
   every case. */
sxml_cli_exit_code sxml_query_run_start(sxml_query_run *run);

/* Reads the EXI options of a command with SXML_QUERY_EXI_OPTIONS into
   run->exi_options, and --input-format=exi into run->reads_exi
   (query_exi.c). A value that is not one is a usage error (2). Does
   nothing for another command. */
sxml_cli_exit_code sxml_query_run_read_exi_options(sxml_query_run *run);

/* Compiles the --schema of the EXI options into run->exi_schema, once
   the processor exists (query_exi.c). Reports a schema that cannot be
   read (3) or compiled (1). */
sxml_cli_exit_code sxml_query_run_compile_exi_schema(sxml_query_run *run);

/* Decodes the EXI stream contents, read from FILE, into a document node,
   owned, at *document, with the run's EXI options (query_exi.c). uri is
   the document URI and base URI. Reports "FILE: offset N: message" (1
   for a stream that is not EXI or not well-formed, 4 at a limit). */
typedef struct sxml_query_exi_input {
    sxml_byte_view file;
    sxml_byte_view contents;
    sxml_byte_view uri;
} sxml_query_exi_input;

sxml_cli_exit_code sxml_query_run_decode_exi(sxml_query_run *run,
                                             const sxml_query_exi_input *input,
                                             sxml_item *document);

/* The run's result writer (standard output or the --output file) as the
   library's stream. */
sxml_output_stream sxml_query_run_output_stream(sxml_query_run *run);

/* Parses the --context-item document, if the command has the option and
   it is given. Called after the program is compiled, so that under
   --locations=automatic the program decides whether the document keeps
   its locations (D313). Returns SXML_CLI_EXIT_SUCCESS to go on;
   otherwise the diagnostic is written. */
sxml_cli_exit_code sxml_query_run_read_context_item(sxml_query_run *run);

/* Begins writing the file at path (copied) for the run, honouring
   --force, and writes its stream to *stream. Returns
   SXML_CLI_EXIT_SUCCESS, or reports "PROGRAM COMMAND: 'PATH' exists; give
   --force to replace it" or "cannot write 'PATH'" and returns
   SXML_CLI_EXIT_INPUT_OUTPUT_ERROR (SXML_CLI_EXIT_INTERNAL_ERROR without
   memory). */
sxml_cli_exit_code sxml_query_run_begin_file(sxml_query_run *run, sxml_byte_view path,
                                             sxml_cli_output_stream *stream);

/* Finish the most recently opened result file while keeping it staged. */
sxml_status sxml_query_run_seal_last_file(sxml_query_run *run);

/* Writes "PROGRAM COMMAND: " to standard error, the start of a
   diagnostic of the run's own. */
void sxml_query_run_write_prefix(const sxml_query_run *run);

/* Parses FILE (- for standard input) into a document node, owned, at
   *document; decodes it as EXI when run->reads_exi. Returns SXML_CLI_EXIT_SUCCESS, or reports "cannot read" (3)
   or "FILE:LINE:COLUMN: message" (1 when not well-formed, 4 at a limit). */
sxml_cli_exit_code sxml_query_run_parse_document(sxml_query_run *run, sxml_byte_view file,
                                                 sxml_item *document);

/* Ends the run: with exit_code SXML_CLI_EXIT_SUCCESS, commits every file
   it writes, in the order they were begun (a failure is reported and
   exits 3); otherwise abandons them, so that a failed command leaves no
   file behind. Releases what the run holds and returns the exit code. */
sxml_cli_exit_code sxml_query_run_finish(sxml_query_run *run, sxml_cli_exit_code exit_code);

/* The run's trace sink: fn:trace and fn:message write each event to
   standard error as one line, "LABEL: VALUE" (include/sxml/processor.h,
   sxml_stream_trace_sink). The processor of the run has it. */
sxml_trace_sink sxml_query_run_trace_sink(const sxml_query_run *run);

/* The static context with the --param declarations (none for BIND). */
sxml_static_context_configuration sxml_query_run_static_context(const sxml_query_run *run);

/* The dynamic context with the --param bindings and the context item. */
sxml_dynamic_context_configuration sxml_query_run_dynamic_context(const sxml_query_run *run);

/* Whether the option long_name is given; false for an option the command
   does not have. */
bool sxml_query_has_option(const sxml_cli_invocation *invocation, sxml_byte_view long_name);

/* The method --method names; false when it is not given. */
bool sxml_query_find_method(const sxml_cli_invocation *invocation,
                            sxml_serialization_method *method);

/* A query error to report: "SOURCE:LINE:COLUMN: err:CODE: description". */
typedef struct sxml_query_failure {
    /* "expression", or the query file's name. */
    sxml_byte_view source_name;
    const sxml_error_record *error_record;
    sxml_status status;
    /* The compiled query the error came from is not released yet, so the
       location's source name (borrowed from it) can be read: an error
       raised in a library module then names that module's file. */
    bool has_live_location;
} sxml_query_failure;

/* Reports failure on standard error (nothing for an output failure) and
   returns its exit code: 1 for a static, type or dynamic error, 3 for
   input/output, 4 otherwise. When the error's value holds a node whose
   document kept its locations, a second line names it:
   "FILE:LINE:COLUMN: the node the error names" (D313, D318). */
sxml_cli_exit_code sxml_query_run_fail(const sxml_query_run *run,
                                       const sxml_query_failure *failure);

/* A result to write to the run's result writer (standard output or the
   --output file), followed by a line feed when it is not empty (and the
   method is not csv, whose records end with one). */
typedef struct sxml_query_output {
    bool preserves_cdata_sections;
    sxml_sequence result;
    sxml_serialization_parameters serialization_parameters;
    sxml_error_record *error_record;
} sxml_query_output;

SXML_NODISCARD sxml_status sxml_query_run_write(const sxml_query_run *run,
                                                const sxml_query_output *output);
