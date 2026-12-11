#pragma once

#include "cli_command.h"

/*
 * The sxml program: its command table and command functions (docs/CLI.md).
 *
 * A command is one command_<name>.c file holding its function and its
 * options, plus one entry in the table in program.c. Command functions use
 * only the public sxml API and the CLI framework; they never touch stdio.
 */

/* The table of the sxml program. Static data; valid for the whole run. */
const sxml_cli_program *sxml_program(void);

/* The "bundle" command (command_bundle.c). */
extern const sxml_cli_command sxml_bundle_command;

/* The "check" command (command_check.c). */
extern const sxml_cli_command sxml_check_command;

/* The "compile" command (command_compile.c). */
extern const sxml_cli_command sxml_compile_command;

/* The "decode" command (command_decode.c). */
extern const sxml_cli_command sxml_decode_command;

/* The "encode" command (command_encode.c). */
extern const sxml_cli_command sxml_encode_command;

/* The "run" command (command_run.c). */
extern const sxml_cli_command sxml_run_command;

/* The "serialize" command (command_serialize.c). */
extern const sxml_cli_command sxml_serialize_command;

/* The "transform" command (command_transform.c). */
extern const sxml_cli_command sxml_transform_command;

/* The "validate" command (command_validate.c). */
extern const sxml_cli_command sxml_validate_command;

/* The "version" command (command_version.c). */
extern const sxml_cli_command sxml_version_command;

/* The "xpath" command (command_xpath.c). */
extern const sxml_cli_command sxml_xpath_command;

/* The "xquery" command (command_xquery.c). */
extern const sxml_cli_command sxml_xquery_command;
