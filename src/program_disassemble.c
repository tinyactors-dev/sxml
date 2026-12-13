#include "sxml/program.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "bytecode_internal.h"
#include "decimal_internal.h"
#include "function_library_internal.h"
#include "ir_internal.h"
#include "sxml/name.h"
#include "sxml/xdm.h"

/*
 * Structured bytecode inspection and push-streaming disassembler
 * (TEXT, JSON, XML) over sxml_program_view.
 *
 * Depends only on IR/bytecode/name/item internals so linking it never pulls
 * in any language compiler (D227). Uses a fixed stack chunk buffer (O(1)
 * memory, zero heap allocation except optional double formatting via the
 * unit's allocator) and no C recursion (D71).
 */

enum {
    SXML_DISASSEMBLY_CHUNK_CAPACITY = 2048U,
    SXML_CONSTANT_PREVIEW_ITEM_LIMIT = 8U,
    SXML_CONSTANT_PREVIEW_BYTE_LIMIT = 128U,
};

typedef enum writer_escape_mode {
    SXML_WRITER_ESCAPE_NONE = 0,
    SXML_WRITER_ESCAPE_JSON = 1,
    SXML_WRITER_ESCAPE_XML = 2,
} writer_escape_mode;

typedef struct disassembly_writer {
    sxml_output_stream output_stream;
    const sxml_ir_unit *unit;
    const sxml_bytecode_program *program;
    const sxml_name_pool *name_pool;
    const sxml_type_registry *type_registry;
    writer_escape_mode escape_mode;
    sxml_status status;
    size_t chunk_used;
    uint8_t chunk[SXML_DISASSEMBLY_CHUNK_CAPACITY];
} disassembly_writer;

/* ----------------------------------------------------- Stream chunking */

static void writer_flush(disassembly_writer *writer) {
    if (writer->status != SXML_STATUS_OK || writer->chunk_used == 0) {
        writer->chunk_used = 0;
        return;
    }
    const sxml_byte_view slice = {.bytes = writer->chunk, .byte_count = writer->chunk_used};
    writer->chunk_used = 0;
    writer->status = sxml_output_stream_write(writer->output_stream, slice);
}

static void writer_put_raw_byte(disassembly_writer *writer, uint8_t byte) {
    if (writer->status != SXML_STATUS_OK) {
        return;
    }
    if (writer->chunk_used == SXML_DISASSEMBLY_CHUNK_CAPACITY) {
        writer_flush(writer);
        if (writer->status != SXML_STATUS_OK) {
            return;
        }
    }
    writer->chunk[writer->chunk_used] = byte;
    writer->chunk_used += 1U;
}

static void writer_put_raw_bytes(disassembly_writer *writer, sxml_byte_view bytes) {
    if (writer->status != SXML_STATUS_OK || bytes.byte_count == 0) {
        return;
    }
    size_t offset = 0;
    while (offset < bytes.byte_count && writer->status == SXML_STATUS_OK) {
        const size_t available = SXML_DISASSEMBLY_CHUNK_CAPACITY - writer->chunk_used;
        const size_t remaining = bytes.byte_count - offset;
        const size_t copy_count = remaining < available ? remaining : available;
        memcpy(writer->chunk + writer->chunk_used, bytes.bytes + offset, copy_count);
        writer->chunk_used += copy_count;
        offset += copy_count;
        if (writer->chunk_used == SXML_DISASSEMBLY_CHUNK_CAPACITY) {
            writer_flush(writer);
        }
    }
}

static uint8_t hex_digit(uint8_t nibble) {
    static const uint8_t digits[17] = "0123456789abcdef";
    return digits[nibble & 0x0FU];
}

static void writer_put_bytes(disassembly_writer *writer, sxml_byte_view bytes) {
    if (writer->status != SXML_STATUS_OK || bytes.byte_count == 0) {
        return;
    }
    switch (writer->escape_mode) {
    case SXML_WRITER_ESCAPE_NONE:
        writer_put_raw_bytes(writer, bytes);
        return;
    case SXML_WRITER_ESCAPE_JSON:
        for (size_t offset = 0; offset < bytes.byte_count && writer->status == SXML_STATUS_OK;
             offset += 1U) {
            const uint8_t byte = bytes.bytes[offset];
            switch (byte) {
            case '"':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\\""));
                break;
            case '\\':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\\\"));
                break;
            case '\b':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\b"));
                break;
            case '\f':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\f"));
                break;
            case '\n':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\n"));
                break;
            case '\r':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\r"));
                break;
            case '\t':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\t"));
                break;
            default:
                if (byte < 0x20U) {
                    uint8_t escape[6] = {'\\', 'u', '0', '0', hex_digit(byte >> 4U),
                                         hex_digit(byte)};
                    writer_put_raw_bytes(
                        writer, (sxml_byte_view){.bytes = escape, .byte_count = sizeof(escape)});
                } else {
                    writer_put_raw_byte(writer, byte);
                }
                break;
            }
        }
        return;
    case SXML_WRITER_ESCAPE_XML:
        for (size_t offset = 0; offset < bytes.byte_count && writer->status == SXML_STATUS_OK;
             offset += 1U) {
            const uint8_t byte = bytes.bytes[offset];
            switch (byte) {
            case '&':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("&amp;"));
                break;
            case '<':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("&lt;"));
                break;
            case '>':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("&gt;"));
                break;
            case '"':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("&quot;"));
                break;
            case '\r':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("&#xD;"));
                break;
            case '\n':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("&#xA;"));
                break;
            case '\t':
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("&#x9;"));
                break;
            default:
                /* XML 1.0 forbids other C0 control characters; substitute U+FFFD. */
                if (byte < 0x20U) {
                    static const uint8_t replacement[3] = {0xEFU, 0xBFU, 0xBDU};
                    writer_put_raw_bytes(
                        writer,
                        (sxml_byte_view){.bytes = replacement, .byte_count = sizeof(replacement)});
                } else {
                    writer_put_raw_byte(writer, byte);
                }
                break;
            }
        }
        return;
    }
}

static void writer_put_unsigned(disassembly_writer *writer, uint64_t number) {
    uint8_t digits[24];
    size_t count = 0;
    uint64_t remaining = number;
    do {
        digits[count] = (uint8_t)('0' + (remaining % 10U));
        count += 1U;
        remaining /= 10U;
    } while (remaining != 0);
    for (size_t position = count; position > 0; position -= 1U) {
        writer_put_bytes(writer,
                         (sxml_byte_view){.bytes = &digits[position - 1U], .byte_count = 1U});
    }
}

static void writer_put_signed(disassembly_writer *writer, int64_t number) {
    if (number < 0) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("-"));
        const uint64_t magnitude = (uint64_t)(-(number + 1)) + 1U;
        writer_put_unsigned(writer, magnitude);
        return;
    }
    writer_put_unsigned(writer, (uint64_t)number);
}

static void writer_put_padded_pc(disassembly_writer *writer, uint32_t instruction_number) {
    uint8_t digits[12];
    size_t count = 0;
    uint32_t remaining = instruction_number;
    do {
        digits[count] = (uint8_t)('0' + (remaining % 10U));
        count += 1U;
        remaining /= 10U;
    } while (remaining != 0);
    while (count < 4U) {
        digits[count] = '0';
        count += 1U;
    }
    for (size_t position = count; position > 0; position -= 1U) {
        writer_put_bytes(writer,
                         (sxml_byte_view){.bytes = &digits[position - 1U], .byte_count = 1U});
    }
}

/* --------------------------------------------------- Metadata helpers */

static const sxml_ir_unit *resolve_unit(sxml_program_view view) {
    if (view.internal_unit == NULL || view.language == SXML_PROGRAM_LANGUAGE_NONE) {
        return NULL;
    }
    const sxml_ir_unit *unit = (const sxml_ir_unit *)view.internal_unit;
    if (unit->bytecode == NULL || unit->bytecode->instruction_count < 1U) {
        return NULL;
    }
    return unit;
}

static sxml_byte_view language_name(sxml_program_language language) {
    switch (language) {
    case SXML_PROGRAM_LANGUAGE_NONE:
        return SXML_BYTE_VIEW_FROM_LITERAL("none");
    case SXML_PROGRAM_LANGUAGE_XPATH:
        return SXML_BYTE_VIEW_FROM_LITERAL("xpath");
    case SXML_PROGRAM_LANGUAGE_XQUERY:
        return SXML_BYTE_VIEW_FROM_LITERAL("xquery");
    case SXML_PROGRAM_LANGUAGE_XSLT:
        return SXML_BYTE_VIEW_FROM_LITERAL("xslt");
    case SXML_PROGRAM_LANGUAGE_SCHEMATRON:
        return SXML_BYTE_VIEW_FROM_LITERAL("schematron");
    }
    return SXML_BYTE_VIEW_FROM_LITERAL("unknown");
}

static sxml_byte_view opcode_mnemonic(uint8_t raw_opcode) {
    if (raw_opcode >= SXML_BYTECODE_OPCODE_COUNT) {
        return SXML_BYTE_VIEW_FROM_LITERAL("UNKNOWN");
    }
    const sxml_bytecode_opcode opcode = (sxml_bytecode_opcode)raw_opcode;
    switch (opcode) {
    case SXML_BYTECODE_NOP:
        return SXML_BYTE_VIEW_FROM_LITERAL("NOP");
    case SXML_BYTECODE_LOAD_ATOM:
        return SXML_BYTE_VIEW_FROM_LITERAL("LOAD_ATOM");
    case SXML_BYTECODE_UNARY:
        return SXML_BYTE_VIEW_FROM_LITERAL("UNARY");
    case SXML_BYTECODE_DOCUMENT_ORDER:
        return SXML_BYTE_VIEW_FROM_LITERAL("DOCUMENT_ORDER");
    case SXML_BYTECODE_FUNCTION_DEFINITION:
        return SXML_BYTE_VIEW_FROM_LITERAL("FUNCTION_DEFINITION");
    case SXML_BYTECODE_GLOBAL_READ:
        return SXML_BYTE_VIEW_FROM_LITERAL("GLOBAL_READ");
    case SXML_BYTECODE_JUMP:
        return SXML_BYTE_VIEW_FROM_LITERAL("JUMP");
    case SXML_BYTECODE_JUMP_IF_FALSE_SLOT:
        return SXML_BYTE_VIEW_FROM_LITERAL("JUMP_IF_FALSE_SLOT");
    case SXML_BYTECODE_JUMP_IF_FALSE_ATOM:
        return SXML_BYTE_VIEW_FROM_LITERAL("JUMP_IF_FALSE_ATOM");
    case SXML_BYTECODE_SWITCH_ELEMENT:
        return SXML_BYTE_VIEW_FROM_LITERAL("SWITCH_ELEMENT");
    case SXML_BYTECODE_RAISE:
        return SXML_BYTE_VIEW_FROM_LITERAL("RAISE");
    case SXML_BYTECODE_SEQUENCE:
        return SXML_BYTE_VIEW_FROM_LITERAL("SEQUENCE");
    case SXML_BYTECODE_BINARY:
        return SXML_BYTE_VIEW_FROM_LITERAL("BINARY");
    case SXML_BYTECODE_LOOKUP:
        return SXML_BYTE_VIEW_FROM_LITERAL("LOOKUP");
    case SXML_BYTECODE_STEP:
        return SXML_BYTE_VIEW_FROM_LITERAL("STEP");
    case SXML_BYTECODE_CAST:
        return SXML_BYTE_VIEW_FROM_LITERAL("CAST");
    case SXML_BYTECODE_CASTABLE:
        return SXML_BYTE_VIEW_FROM_LITERAL("CASTABLE");
    case SXML_BYTECODE_INSTANCE_OF:
        return SXML_BYTE_VIEW_FROM_LITERAL("INSTANCE_OF");
    case SXML_BYTECODE_TREAT:
        return SXML_BYTE_VIEW_FROM_LITERAL("TREAT");
    case SXML_BYTECODE_COERCE:
        return SXML_BYTE_VIEW_FROM_LITERAL("COERCE");
    case SXML_BYTECODE_MAP_CONSTRUCTOR:
        return SXML_BYTE_VIEW_FROM_LITERAL("MAP_CONSTRUCTOR");
    case SXML_BYTECODE_ARRAY_CONSTRUCTOR:
        return SXML_BYTE_VIEW_FROM_LITERAL("ARRAY_CONSTRUCTOR");
    case SXML_BYTECODE_FUNCTION_REFERENCE:
        return SXML_BYTE_VIEW_FROM_LITERAL("FUNCTION_REFERENCE");
    case SXML_BYTECODE_STATIC_CALL:
        return SXML_BYTE_VIEW_FROM_LITERAL("STATIC_CALL");
    case SXML_BYTECODE_DYNAMIC_CALL:
        return SXML_BYTE_VIEW_FROM_LITERAL("DYNAMIC_CALL");
    case SXML_BYTECODE_MAP:
        return SXML_BYTE_VIEW_FROM_LITERAL("MAP");
    case SXML_BYTECODE_FILTER:
        return SXML_BYTE_VIEW_FROM_LITERAL("FILTER");
    case SXML_BYTECODE_QUANTIFIED:
        return SXML_BYTE_VIEW_FROM_LITERAL("QUANTIFIED");
    case SXML_BYTECODE_SORT:
        return SXML_BYTE_VIEW_FROM_LITERAL("SORT");
    case SXML_BYTECODE_TRY_CATCH:
        return SXML_BYTE_VIEW_FROM_LITERAL("TRY_CATCH");
    case SXML_BYTECODE_CONSTRUCT_NODE:
        return SXML_BYTE_VIEW_FROM_LITERAL("CONSTRUCT_NODE");
    case SXML_BYTECODE_APPLY_TEMPLATES:
        return SXML_BYTE_VIEW_FROM_LITERAL("APPLY_TEMPLATES");
    case SXML_BYTECODE_STREAM:
        return SXML_BYTE_VIEW_FROM_LITERAL("STREAM");
    case SXML_BYTECODE_MERGE:
        return SXML_BYTE_VIEW_FROM_LITERAL("MERGE");
    case SXML_BYTECODE_DEFER_BIND:
        return SXML_BYTE_VIEW_FROM_LITERAL("DEFER_BIND");
    case SXML_BYTECODE_TRY_PLAN:
        return SXML_BYTE_VIEW_FROM_LITERAL("TRY_PLAN");
    case SXML_BYTECODE_OPCODE_COUNT:
        return SXML_BYTE_VIEW_FROM_LITERAL("UNKNOWN");
    }
    return SXML_BYTE_VIEW_FROM_LITERAL("UNKNOWN");
}

static sxml_byte_view resolve_source_name(const sxml_ir_unit *unit, uint32_t module_number) {
    if (module_number != 0 && module_number < unit->module_count &&
        unit->modules[module_number].source_name.byte_count > 0) {
        return unit->modules[module_number].source_name;
    }
    return unit->source_name;
}

typedef struct resolved_name_views {
    sxml_byte_view namespace_uri;
    sxml_byte_view local_name;
} resolved_name_views;

static resolved_name_views resolve_expanded_name(const sxml_name_pool *name_pool,
                                                 sxml_name_identifier name) {
    resolved_name_views views = {0};
    if (name_pool == NULL || name.index == 0) {
        return views;
    }
    sxml_name_parts parts = {0};
    if (sxml_name_pool_get_name_parts(name_pool, name, &parts) != SXML_STATUS_OK) {
        return views;
    }
    views.local_name = parts.local_name;
    if (parts.namespace_uri.index != SXML_NAMESPACE_NONE) {
        sxml_byte_view uri = {0};
        if (sxml_name_pool_get_namespace_uri(name_pool, parts.namespace_uri, &uri) ==
            SXML_STATUS_OK) {
            views.namespace_uri = uri;
        }
    }
    return views;
}

static uint32_t instruction_branch_target(const sxml_bytecode_program *program,
                                          sxml_bytecode_instruction instruction) {
    if (instruction.opcode >= SXML_BYTECODE_OPCODE_COUNT) {
        return 0;
    }
    switch ((sxml_bytecode_opcode)instruction.opcode) {
    case SXML_BYTECODE_JUMP:
    case SXML_BYTECODE_JUMP_IF_FALSE_SLOT:
        return instruction.operand;
    case SXML_BYTECODE_JUMP_IF_FALSE_ATOM:
        if (instruction.operand < program->branch_count) {
            return program->branches[instruction.operand].else_pc;
        }
        return 0;
    case SXML_BYTECODE_SWITCH_ELEMENT:
        if (instruction.operand < program->switch_count) {
            return program->switches[instruction.operand].default_pc;
        }
        return 0;
    case SXML_BYTECODE_MAP:
        if (instruction.operand < program->map_count) {
            return program->maps[instruction.operand].body_pc;
        }
        return 0;
    case SXML_BYTECODE_FILTER:
        if (instruction.operand < program->filter_count) {
            return program->filters[instruction.operand].predicate_pc;
        }
        return 0;
    case SXML_BYTECODE_QUANTIFIED:
        if (instruction.operand < program->quantified_count) {
            return program->quantifieds[instruction.operand].condition_pc;
        }
        return 0;
    case SXML_BYTECODE_TRY_CATCH:
        if (instruction.operand < program->try_catch_count) {
            return program->try_catches[instruction.operand].body_pc;
        }
        return 0;
    case SXML_BYTECODE_DEFER_BIND:
        if (instruction.operand < program->defer_count) {
            return program->defers[instruction.operand].bound_pc;
        }
        return 0;
    case SXML_BYTECODE_TRY_PLAN:
        if (instruction.operand < program->plan_hook_count) {
            return program->plan_hooks[instruction.operand].skip_pc;
        }
        return 0;
    case SXML_BYTECODE_CONSTRUCT_NODE:
        if (instruction.operand < program->node_count) {
            return program->nodes[instruction.operand].content_pc;
        }
        return 0;
    case SXML_BYTECODE_STREAM:
        if (instruction.operand > 0 && instruction.operand < program->stream_count) {
            return program->streams[instruction.operand].body_pc;
        }
        return 0;
    case SXML_BYTECODE_MERGE:
        if (instruction.operand < program->merge_count) {
            return program->merges[instruction.operand].body_pc;
        }
        return 0;
    case SXML_BYTECODE_NOP:
    case SXML_BYTECODE_LOAD_ATOM:
    case SXML_BYTECODE_UNARY:
    case SXML_BYTECODE_DOCUMENT_ORDER:
    case SXML_BYTECODE_FUNCTION_DEFINITION:
    case SXML_BYTECODE_GLOBAL_READ:
    case SXML_BYTECODE_RAISE:
    case SXML_BYTECODE_SEQUENCE:
    case SXML_BYTECODE_BINARY:
    case SXML_BYTECODE_LOOKUP:
    case SXML_BYTECODE_STEP:
    case SXML_BYTECODE_CAST:
    case SXML_BYTECODE_CASTABLE:
    case SXML_BYTECODE_INSTANCE_OF:
    case SXML_BYTECODE_TREAT:
    case SXML_BYTECODE_COERCE:
    case SXML_BYTECODE_MAP_CONSTRUCTOR:
    case SXML_BYTECODE_ARRAY_CONSTRUCTOR:
    case SXML_BYTECODE_FUNCTION_REFERENCE:
    case SXML_BYTECODE_STATIC_CALL:
    case SXML_BYTECODE_DYNAMIC_CALL:
    case SXML_BYTECODE_SORT:
    case SXML_BYTECODE_APPLY_TEMPLATES:
    case SXML_BYTECODE_OPCODE_COUNT:
        return 0;
    }
    return 0;
}

/* ------------------------------------------- O(1) structured getters */

sxml_status sxml_program_describe(sxml_program_view view, sxml_program_description *description) {
    if (description == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_ir_unit *unit = resolve_unit(view);
    if (unit == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_bytecode_program *program = unit->bytecode;
    *description = (sxml_program_description){
        .language = view.language,
        .function_count = program->function_count > 0U ? program->function_count - 1U : 0U,
        .instruction_count = program->instruction_count > 0U ? program->instruction_count - 1U : 0U,
        .constant_count = unit->constant_count > 0U ? unit->constant_count - 1U : 0U,
        .global_count = unit->global_variable_count > 0U ? unit->global_variable_count - 1U : 0U,
        .module_count = unit->module_count > 0U ? unit->module_count - 1U : 0U,
        .span_count = program->span_count,
        .has_ir = unit->expression_count > 1U,
    };
    return SXML_STATUS_OK;
}

sxml_status sxml_program_describe_function(sxml_program_view view, uint32_t function_index,
                                           sxml_program_function_description *description) {
    if (description == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_ir_unit *unit = resolve_unit(view);
    if (unit == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_bytecode_program *program = unit->bytecode;
    if (function_index == 0 || function_index >= program->function_count ||
        function_index >= unit->function_count) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_ir_function *ir_function = &unit->functions[function_index];
    const sxml_bytecode_function *bytecode_function = &program->functions[function_index];
    const sxml_name_pool *name_pool =
        unit->item_heap != NULL ? sxml_item_heap_get_name_pool(unit->item_heap) : NULL;
    const resolved_name_views name = resolve_expanded_name(name_pool, ir_function->function_name);
    *description = (sxml_program_function_description){
        .function_index = function_index,
        .namespace_uri = name.namespace_uri,
        .local_name = name.local_name,
        .parameter_count = ir_function->parameter_count,
        .slot_count = ir_function->slot_count,
        .entry_pc = bytecode_function->entry_pc,
        .first_pc = bytecode_function->first_pc,
        .instruction_count = bytecode_function->instruction_count,
        .source_name = resolve_source_name(unit, ir_function->module_number),
        .line_number = ir_function->source_span.line_number,
        .column_number = ir_function->source_span.column_number,
        .is_main = function_index == 1U,
    };
    return SXML_STATUS_OK;
}

sxml_status sxml_program_describe_instruction(sxml_program_view view, uint32_t instruction_number,
                                              sxml_program_instruction_description *description) {
    if (description == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_ir_unit *unit = resolve_unit(view);
    if (unit == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_bytecode_program *program = unit->bytecode;
    if (instruction_number == 0 || instruction_number >= program->instruction_count) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_bytecode_instruction instruction = program->instructions[instruction_number];
    const sxml_bytecode_span_entry span = sxml_bytecode_lookup_span(program, instruction_number);
    *description = (sxml_program_instruction_description){
        .pc = instruction_number,
        .opcode = instruction.opcode,
        .flags = instruction.flags,
        .destination = instruction.destination,
        .operand = instruction.operand,
        .branch_target_pc = instruction_branch_target(program, instruction),
        .mnemonic = opcode_mnemonic(instruction.opcode),
        .source_name = span.source_span.line_number > 0 || span.module_number > 0
                           ? resolve_source_name(unit, span.module_number)
                           : (sxml_byte_view){0},
        .line_number = span.source_span.line_number,
        .column_number = span.source_span.column_number,
    };
    return SXML_STATUS_OK;
}

/* ------------------------------------------- Decoded operand printers */

static sxml_byte_view well_known_prefix(sxml_namespace_uri_identifier namespace_uri) {
    switch (namespace_uri.index) {
    case SXML_NAMESPACE_XML:
        return SXML_BYTE_VIEW_FROM_LITERAL("xml");
    case SXML_NAMESPACE_XML_SCHEMA:
        return SXML_BYTE_VIEW_FROM_LITERAL("xs");
    case SXML_NAMESPACE_FUNCTIONS:
        return SXML_BYTE_VIEW_FROM_LITERAL("fn");
    case SXML_NAMESPACE_MAP_FUNCTIONS:
        return SXML_BYTE_VIEW_FROM_LITERAL("map");
    case SXML_NAMESPACE_ARRAY_FUNCTIONS:
        return SXML_BYTE_VIEW_FROM_LITERAL("array");
    case SXML_NAMESPACE_MATH_FUNCTIONS:
        return SXML_BYTE_VIEW_FROM_LITERAL("math");
    case SXML_NAMESPACE_ERRORS:
        return SXML_BYTE_VIEW_FROM_LITERAL("err");
    case SXML_NAMESPACE_LOCAL_FUNCTIONS:
        return SXML_BYTE_VIEW_FROM_LITERAL("local");
    case SXML_NAMESPACE_XSLT:
        return SXML_BYTE_VIEW_FROM_LITERAL("xsl");
    case SXML_NAMESPACE_EXPATH_BINARY:
        return SXML_BYTE_VIEW_FROM_LITERAL("bin");
    case SXML_NAMESPACE_EXPATH_FILE:
        return SXML_BYTE_VIEW_FROM_LITERAL("file");
    case SXML_NAMESPACE_SXML:
        return SXML_BYTE_VIEW_FROM_LITERAL("sxml");
    case SXML_NAMESPACE_TREE_SITTER:
        return SXML_BYTE_VIEW_FROM_LITERAL("tree-sitter");
    case SXML_NAMESPACE_EXI:
        return SXML_BYTE_VIEW_FROM_LITERAL("exi");
    case SXML_NAMESPACE_GRAPH:
        return SXML_BYTE_VIEW_FROM_LITERAL("graph");
    case SXML_NAMESPACE_LEX:
        return SXML_BYTE_VIEW_FROM_LITERAL("lex");
    default:
        return (sxml_byte_view){0};
    }
}

static void write_expanded_name(disassembly_writer *writer, sxml_name_identifier name) {
    if (writer->name_pool == NULL || name.index == 0) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("?"));
        return;
    }
    sxml_name_parts parts = {0};
    if (sxml_name_pool_get_name_parts(writer->name_pool, name, &parts) != SXML_STATUS_OK) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("?"));
        return;
    }
    const sxml_byte_view prefix = well_known_prefix(parts.namespace_uri);
    if (prefix.byte_count > 0) {
        writer_put_bytes(writer, prefix);
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(":"));
    } else if (parts.namespace_uri.index != SXML_NAMESPACE_NONE) {
        sxml_byte_view uri = {0};
        if (sxml_name_pool_get_namespace_uri(writer->name_pool, parts.namespace_uri, &uri) ==
            SXML_STATUS_OK) {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("Q{"));
            writer_put_bytes(writer, uri);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("}"));
        }
    }
    writer_put_bytes(writer, parts.local_name);
}

static sxml_byte_view occurrence_suffix(sxml_occurrence occurrence) {
    switch (occurrence) {
    case SXML_OCCURRENCE_ZERO:
    case SXML_OCCURRENCE_EXACTLY_ONE:
        return (sxml_byte_view){0};
    case SXML_OCCURRENCE_ZERO_OR_ONE:
        return SXML_BYTE_VIEW_FROM_LITERAL("?");
    case SXML_OCCURRENCE_ONE_OR_MORE:
        return SXML_BYTE_VIEW_FROM_LITERAL("+");
    case SXML_OCCURRENCE_ZERO_OR_MORE:
        return SXML_BYTE_VIEW_FROM_LITERAL("*");
    }
    return (sxml_byte_view){0};
}

static void write_type_name(disassembly_writer *writer, sxml_type_identifier type_identifier) {
    if (type_identifier.index == 0 || writer->type_registry == NULL) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("item()"));
        return;
    }
    sxml_type_description description = {0};
    if (sxml_type_registry_describe_type(writer->type_registry, type_identifier, &description) !=
        SXML_STATUS_OK) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("type#"));
        writer_put_unsigned(writer, type_identifier.index);
        return;
    }
    if (description.type_name.index != 0) {
        write_expanded_name(writer, description.type_name);
        return;
    }
    writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("type#"));
    writer_put_unsigned(writer, type_identifier.index);
}

static void write_sequence_type_summary(disassembly_writer *writer,
                                        sxml_sequence_type sequence_type) {
    if (sequence_type.occurrence == SXML_OCCURRENCE_ZERO) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("empty-sequence()"));
        return;
    }
    write_type_name(writer, sequence_type.item_type);
    writer_put_bytes(writer, occurrence_suffix(sequence_type.occurrence));
}

static void write_quoted_preview(disassembly_writer *writer, sxml_byte_view text) {
    writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\""));
    const size_t limit =
        text.byte_count > SXML_CONSTANT_PREVIEW_BYTE_LIMIT ? SXML_CONSTANT_PREVIEW_BYTE_LIMIT : text.byte_count;
    for (size_t offset = 0; offset < limit; offset += 1U) {
        const uint8_t byte = text.bytes[offset];
        switch (byte) {
        case '"':
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\\""));
            break;
        case '\\':
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\\\"));
            break;
        case '\n':
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\n"));
            break;
        case '\r':
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\r"));
            break;
        case '\t':
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\\t"));
            break;
        default:
            if (byte < 0x20U) {
                uint8_t escape[4] = {'\\', 'x', hex_digit(byte >> 4U), hex_digit(byte)};
                writer_put_bytes(
                    writer, (sxml_byte_view){.bytes = escape, .byte_count = sizeof(escape)});
            } else {
                writer_put_bytes(writer, (sxml_byte_view){.bytes = &byte, .byte_count = 1U});
            }
            break;
        }
    }
    if (text.byte_count > limit) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("..."));
    }
    writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\""));
}

static void write_atomic_preview(disassembly_writer *writer, sxml_item item) {
    sxml_atomic_datum datum = {0};
    if (sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("?"));
        return;
    }
    const sxml_type_identifier type = sxml_item_get_type_annotation(item);
    switch (datum.datum_kind) {
    case SXML_DATUM_KIND_BOOLEAN:
        writer_put_bytes(writer, datum.datum_details.boolean
                                     ? SXML_BYTE_VIEW_FROM_LITERAL("true()")
                                     : SXML_BYTE_VIEW_FROM_LITERAL("false()"));
        return;
    case SXML_DATUM_KIND_INTEGER:
        writer_put_signed(writer, datum.datum_details.integer);
        return;
    case SXML_DATUM_KIND_DECIMAL:
        writer_put_bytes(writer, datum.datum_details.decimal_text);
        return;
    case SXML_DATUM_KIND_STRING:
        write_quoted_preview(writer, datum.datum_details.string.utf8);
        return;
    case SXML_DATUM_KIND_QNAME:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("#"));
        write_expanded_name(writer, datum.datum_details.qname.expanded_name);
        return;
    case SXML_DATUM_KIND_DOUBLE: {
        const double number = datum.datum_details.double_number;
        if (number == number && number - number == 0.0) {
            sxml_decimal decimal = {0};
            const sxml_decimal_configuration configuration = {
                .allocator = writer->unit->allocator,
                .maximum_digit_count = SXML_DECIMAL_DEFAULT_MAXIMUM_DIGIT_COUNT,
                .division_digit_count = SXML_DECIMAL_DEFAULT_DIVISION_DIGIT_COUNT,
            };
            if (sxml_decimal_from_double_shortest(&configuration, number, &decimal) ==
                SXML_STATUS_OK) {
                uint8_t digits[64];
                sxml_byte_view text = {0};
                const sxml_status format_status = sxml_decimal_write_canonical_text(
                    &decimal, (sxml_memory_view){.bytes = digits, .byte_count = sizeof(digits)},
                    &text);
                sxml_decimal_finalize(&decimal);
                if (format_status == SXML_STATUS_OK) {
                    writer_put_bytes(writer, text);
                    writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("e0"));
                    return;
                }
            }
        }
        write_type_name(writer, type);
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("(...)"));
        return;
    }
    case SXML_DATUM_KIND_FLOAT:
    case SXML_DATUM_KIND_DATE_TIME:
    case SXML_DATUM_KIND_DURATION:
    case SXML_DATUM_KIND_BINARY:
        write_type_name(writer, type);
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("(...)"));
        return;
    }
}

static void write_constant_preview(disassembly_writer *writer, uint32_t constant_index) {
    if (constant_index == 0 || constant_index >= writer->unit->constant_count) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("?"));
        return;
    }
    const sxml_sequence sequence =
        sxml_ir_unit_get_constant(writer->unit, (sxml_ir_constant_index){.value = constant_index});
    uint64_t item_count = 0;
    if (sxml_sequence_count(sequence, NULL, &item_count) != SXML_STATUS_OK) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("?"));
        return;
    }
    if (item_count == 0) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("()"));
        return;
    }
    if (item_count > 1U) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("("));
    }
    const uint64_t limit =
        item_count > SXML_CONSTANT_PREVIEW_ITEM_LIMIT ? SXML_CONSTANT_PREVIEW_ITEM_LIMIT : item_count;
    for (uint64_t item_index = 0; item_index < limit; item_index += 1U) {
        if (item_index > 0) {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", "));
        }
        sxml_item item = {0};
        if (sxml_sequence_get_item(
                sequence, (sxml_item_request){.item_index = item_index, .error_record = NULL},
                &item) != SXML_STATUS_OK) {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("?"));
            continue;
        }
        switch (sxml_item_get_kind(item)) {
        case SXML_ITEM_KIND_ATOMIC:
            write_atomic_preview(writer, item);
            break;
        case SXML_ITEM_KIND_NODE:
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("node()"));
            break;
        case SXML_ITEM_KIND_JSON_NODE:
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("jnode()"));
            break;
        case SXML_ITEM_KIND_FUNCTION:
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("function()"));
            break;
        case SXML_ITEM_KIND_MAP:
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("map{...}"));
            break;
        case SXML_ITEM_KIND_ARRAY:
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("array[...]"));
            break;
        }
    }
    if (item_count > limit) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", ..."));
    }
    if (item_count > 1U) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(")"));
    }
}

static void write_atom(disassembly_writer *writer, sxml_ir_atom atom) {
    switch (atom.atom_kind) {
    case SXML_IR_ATOM_KIND_NONE:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("none"));
        return;
    case SXML_IR_ATOM_KIND_CONSTANT:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("c"));
        writer_put_unsigned(writer, atom.constant.value);
        return;
    case SXML_IR_ATOM_KIND_SLOT:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("r"));
        writer_put_unsigned(writer, atom.slot.value);
        return;
    case SXML_IR_ATOM_KIND_GLOBAL_VARIABLE:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("g"));
        writer_put_unsigned(writer, atom.global_variable.value);
        return;
    }
}

static void write_atom_list(disassembly_writer *writer, sxml_ir_atom_list list) {
    for (uint32_t offset = 0; offset < list.atom_count; offset += 1U) {
        if (offset > 0) {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", "));
        }
        const uint32_t atom_index = list.first_atom_index + offset;
        if (atom_index < writer->unit->atom_count) {
            write_atom(writer, writer->unit->atoms[atom_index]);
        } else {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("?"));
        }
    }
}

static sxml_byte_view binary_operator_name(sxml_ir_binary_operator binary_operator) {
    switch (binary_operator) {
    case SXML_IR_BINARY_OPERATOR_ADD:
        return SXML_BYTE_VIEW_FROM_LITERAL("add");
    case SXML_IR_BINARY_OPERATOR_SUBTRACT:
        return SXML_BYTE_VIEW_FROM_LITERAL("subtract");
    case SXML_IR_BINARY_OPERATOR_MULTIPLY:
        return SXML_BYTE_VIEW_FROM_LITERAL("multiply");
    case SXML_IR_BINARY_OPERATOR_DIVIDE:
        return SXML_BYTE_VIEW_FROM_LITERAL("divide");
    case SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE:
        return SXML_BYTE_VIEW_FROM_LITERAL("integer-divide");
    case SXML_IR_BINARY_OPERATOR_MODULO:
        return SXML_BYTE_VIEW_FROM_LITERAL("modulo");
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("value-equal");
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("value-not-equal");
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
        return SXML_BYTE_VIEW_FROM_LITERAL("value-less");
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("value-less-or-equal");
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
        return SXML_BYTE_VIEW_FROM_LITERAL("value-greater");
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("value-greater-or-equal");
    case SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("general-equal");
    case SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("general-not-equal");
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS:
        return SXML_BYTE_VIEW_FROM_LITERAL("general-less");
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("general-less-or-equal");
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER:
        return SXML_BYTE_VIEW_FROM_LITERAL("general-greater");
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("general-greater-or-equal");
    case SXML_IR_BINARY_OPERATOR_IS:
        return SXML_BYTE_VIEW_FROM_LITERAL("is");
    case SXML_IR_BINARY_OPERATOR_IS_NOT:
        return SXML_BYTE_VIEW_FROM_LITERAL("is-not");
    case SXML_IR_BINARY_OPERATOR_PRECEDES:
        return SXML_BYTE_VIEW_FROM_LITERAL("precedes");
    case SXML_IR_BINARY_OPERATOR_FOLLOWS:
        return SXML_BYTE_VIEW_FROM_LITERAL("follows");
    case SXML_IR_BINARY_OPERATOR_PRECEDES_OR_IS:
        return SXML_BYTE_VIEW_FROM_LITERAL("precedes-or-is");
    case SXML_IR_BINARY_OPERATOR_FOLLOWS_OR_IS:
        return SXML_BYTE_VIEW_FROM_LITERAL("follows-or-is");
    case SXML_IR_BINARY_OPERATOR_RANGE:
        return SXML_BYTE_VIEW_FROM_LITERAL("range");
    case SXML_IR_BINARY_OPERATOR_UNION:
        return SXML_BYTE_VIEW_FROM_LITERAL("union");
    case SXML_IR_BINARY_OPERATOR_INTERSECT:
        return SXML_BYTE_VIEW_FROM_LITERAL("intersect");
    case SXML_IR_BINARY_OPERATOR_EXCEPT:
        return SXML_BYTE_VIEW_FROM_LITERAL("except");
    case SXML_IR_BINARY_OPERATOR_CONCATENATE:
        return SXML_BYTE_VIEW_FROM_LITERAL("concatenate");
    }
    return SXML_BYTE_VIEW_FROM_LITERAL("?");
}

static sxml_byte_view axis_name(sxml_axis axis) {
    switch (axis) {
    case SXML_AXIS_SELF:
        return SXML_BYTE_VIEW_FROM_LITERAL("self");
    case SXML_AXIS_CHILD:
        return SXML_BYTE_VIEW_FROM_LITERAL("child");
    case SXML_AXIS_DESCENDANT:
        return SXML_BYTE_VIEW_FROM_LITERAL("descendant");
    case SXML_AXIS_DESCENDANT_OR_SELF:
        return SXML_BYTE_VIEW_FROM_LITERAL("descendant-or-self");
    case SXML_AXIS_ATTRIBUTE:
        return SXML_BYTE_VIEW_FROM_LITERAL("attribute");
    case SXML_AXIS_NAMESPACE:
        return SXML_BYTE_VIEW_FROM_LITERAL("namespace");
    case SXML_AXIS_FOLLOWING_SIBLING:
        return SXML_BYTE_VIEW_FROM_LITERAL("following-sibling");
    case SXML_AXIS_FOLLOWING_SIBLING_OR_SELF:
        return SXML_BYTE_VIEW_FROM_LITERAL("following-sibling-or-self");
    case SXML_AXIS_FOLLOWING:
        return SXML_BYTE_VIEW_FROM_LITERAL("following");
    case SXML_AXIS_FOLLOWING_OR_SELF:
        return SXML_BYTE_VIEW_FROM_LITERAL("following-or-self");
    case SXML_AXIS_PARENT:
        return SXML_BYTE_VIEW_FROM_LITERAL("parent");
    case SXML_AXIS_ANCESTOR:
        return SXML_BYTE_VIEW_FROM_LITERAL("ancestor");
    case SXML_AXIS_ANCESTOR_OR_SELF:
        return SXML_BYTE_VIEW_FROM_LITERAL("ancestor-or-self");
    case SXML_AXIS_PRECEDING_SIBLING:
        return SXML_BYTE_VIEW_FROM_LITERAL("preceding-sibling");
    case SXML_AXIS_PRECEDING_SIBLING_OR_SELF:
        return SXML_BYTE_VIEW_FROM_LITERAL("preceding-sibling-or-self");
    case SXML_AXIS_PRECEDING:
        return SXML_BYTE_VIEW_FROM_LITERAL("preceding");
    case SXML_AXIS_PRECEDING_OR_SELF:
        return SXML_BYTE_VIEW_FROM_LITERAL("preceding-or-self");
    }
    return SXML_BYTE_VIEW_FROM_LITERAL("?");
}

static sxml_byte_view node_constructor_name(sxml_ir_expression_kind kind) {
    if (kind == SXML_IR_EXPRESSION_KIND_DOCUMENT_CONSTRUCTOR) {
        return SXML_BYTE_VIEW_FROM_LITERAL("document");
    }
    if (kind == SXML_IR_EXPRESSION_KIND_ELEMENT_CONSTRUCTOR) {
        return SXML_BYTE_VIEW_FROM_LITERAL("element");
    }
    if (kind == SXML_IR_EXPRESSION_KIND_ATTRIBUTE_CONSTRUCTOR) {
        return SXML_BYTE_VIEW_FROM_LITERAL("attribute");
    }
    if (kind == SXML_IR_EXPRESSION_KIND_NAMESPACE_CONSTRUCTOR) {
        return SXML_BYTE_VIEW_FROM_LITERAL("namespace");
    }
    if (kind == SXML_IR_EXPRESSION_KIND_TEXT_CONSTRUCTOR) {
        return SXML_BYTE_VIEW_FROM_LITERAL("text");
    }
    if (kind == SXML_IR_EXPRESSION_KIND_COMMENT_CONSTRUCTOR) {
        return SXML_BYTE_VIEW_FROM_LITERAL("comment");
    }
    if (kind == SXML_IR_EXPRESSION_KIND_PROCESSING_INSTRUCTION_CONSTRUCTOR) {
        return SXML_BYTE_VIEW_FROM_LITERAL("processing-instruction");
    }
    if (kind == SXML_IR_EXPRESSION_KIND_SHALLOW_COPY) {
        return SXML_BYTE_VIEW_FROM_LITERAL("shallow-copy");
    }
    return SXML_BYTE_VIEW_FROM_LITERAL("node");
}

static void write_function_target(disassembly_writer *writer, sxml_ir_function_target target) {
    switch (target.target_kind) {
    case SXML_IR_FUNCTION_TARGET_KIND_NONE:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("none"));
        return;
    case SXML_IR_FUNCTION_TARGET_KIND_NATIVE:
        if (target.native_function != NULL) {
            const sxml_byte_view prefix = well_known_prefix(
                sxml_well_known_namespace_identifier(target.native_function->function_namespace));
            if (prefix.byte_count > 0) {
                writer_put_bytes(writer, prefix);
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(":"));
            }
            writer_put_bytes(writer, target.native_function->local_name);
        } else {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("native?"));
        }
        return;
    case SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("fn#"));
        writer_put_unsigned(writer, target.function.value);
        if (target.function.value > 0 && target.function.value < writer->unit->function_count &&
            writer->unit->functions[target.function.value].function_name.index != 0) {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("("));
            write_expanded_name(writer,
                                writer->unit->functions[target.function.value].function_name);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(")"));
        }
        return;
    case SXML_IR_FUNCTION_TARGET_KIND_CONSTRUCTOR:
        write_type_name(writer, target.constructor_type);
        return;
    }
}

static void write_focus(disassembly_writer *writer, sxml_ir_focus focus) {
    writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("focus=("));
    writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("r"));
    writer_put_unsigned(writer, focus.context_value.value);
    if (focus.context_position.value != 0 || focus.context_size.value != 0) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", r"));
        writer_put_unsigned(writer, focus.context_position.value);
        if (focus.context_size.value != 0) {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", r"));
            writer_put_unsigned(writer, focus.context_size.value);
        }
    }
    writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(")"));
}

static bool instruction_writes_destination(sxml_bytecode_instruction instruction) {
    if (instruction.opcode >= SXML_BYTECODE_OPCODE_COUNT) {
        return false;
    }
    switch ((sxml_bytecode_opcode)instruction.opcode) {
    case SXML_BYTECODE_NOP:
    case SXML_BYTECODE_GLOBAL_READ:
    case SXML_BYTECODE_JUMP:
    case SXML_BYTECODE_JUMP_IF_FALSE_SLOT:
    case SXML_BYTECODE_JUMP_IF_FALSE_ATOM:
    case SXML_BYTECODE_SWITCH_ELEMENT:
    case SXML_BYTECODE_RAISE:
    case SXML_BYTECODE_TRY_PLAN:
    case SXML_BYTECODE_OPCODE_COUNT:
        return false;
    case SXML_BYTECODE_LOAD_ATOM:
    case SXML_BYTECODE_UNARY:
    case SXML_BYTECODE_DOCUMENT_ORDER:
    case SXML_BYTECODE_FUNCTION_DEFINITION:
    case SXML_BYTECODE_SEQUENCE:
    case SXML_BYTECODE_BINARY:
    case SXML_BYTECODE_LOOKUP:
    case SXML_BYTECODE_STEP:
    case SXML_BYTECODE_CAST:
    case SXML_BYTECODE_CASTABLE:
    case SXML_BYTECODE_INSTANCE_OF:
    case SXML_BYTECODE_TREAT:
    case SXML_BYTECODE_COERCE:
    case SXML_BYTECODE_MAP_CONSTRUCTOR:
    case SXML_BYTECODE_ARRAY_CONSTRUCTOR:
    case SXML_BYTECODE_FUNCTION_REFERENCE:
    case SXML_BYTECODE_STATIC_CALL:
    case SXML_BYTECODE_DYNAMIC_CALL:
    case SXML_BYTECODE_MAP:
    case SXML_BYTECODE_FILTER:
    case SXML_BYTECODE_QUANTIFIED:
    case SXML_BYTECODE_SORT:
    case SXML_BYTECODE_TRY_CATCH:
    case SXML_BYTECODE_CONSTRUCT_NODE:
    case SXML_BYTECODE_APPLY_TEMPLATES:
    case SXML_BYTECODE_STREAM:
    case SXML_BYTECODE_MERGE:
    case SXML_BYTECODE_DEFER_BIND:
        return true;
    }
    return false;
}

static void write_instruction_operands(disassembly_writer *writer,
                                       sxml_bytecode_instruction instruction) {
    const sxml_bytecode_program *program = writer->program;
    if (instruction.opcode >= SXML_BYTECODE_OPCODE_COUNT) {
        writer_put_unsigned(writer, instruction.operand);
        return;
    }
    switch ((sxml_bytecode_opcode)instruction.opcode) {
    case SXML_BYTECODE_NOP:
    case SXML_BYTECODE_OPCODE_COUNT:
        return;
    case SXML_BYTECODE_LOAD_ATOM:
    case SXML_BYTECODE_DOCUMENT_ORDER:
        write_atom(writer, sxml_bytecode_unpack_atom(instruction.operand));
        return;
    case SXML_BYTECODE_UNARY:
        writer_put_bytes(writer, (instruction.flags & SXML_BYTECODE_FLAG_UNARY_MINUS) != 0
                                     ? SXML_BYTE_VIEW_FROM_LITERAL("- ")
                                     : SXML_BYTE_VIEW_FROM_LITERAL("+ "));
        write_atom(writer, sxml_bytecode_unpack_atom(instruction.operand));
        return;
    case SXML_BYTECODE_FUNCTION_DEFINITION:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("fn#"));
        writer_put_unsigned(writer, instruction.operand);
        return;
    case SXML_BYTECODE_GLOBAL_READ:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("g"));
        writer_put_unsigned(writer, instruction.operand);
        if (instruction.operand > 0 && instruction.operand < writer->unit->global_variable_count) {
            const sxml_name_identifier variable_name =
                writer->unit->global_variables[instruction.operand].variable_name;
            if (variable_name.index != 0) {
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" ($"));
                write_expanded_name(writer, variable_name);
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(")"));
            }
        }
        return;
    case SXML_BYTECODE_JUMP:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("pc "));
        writer_put_unsigned(writer, instruction.operand);
        return;
    case SXML_BYTECODE_JUMP_IF_FALSE_SLOT:
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("r"));
        writer_put_unsigned(writer, instruction.destination);
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" -> pc "));
        writer_put_unsigned(writer, instruction.operand);
        return;
    case SXML_BYTECODE_JUMP_IF_FALSE_ATOM:
        if (instruction.operand < program->branch_count) {
            const sxml_bytecode_branch branch = program->branches[instruction.operand];
            write_atom(writer, branch.condition);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" -> pc "));
            writer_put_unsigned(writer, branch.else_pc);
        }
        return;
    case SXML_BYTECODE_SWITCH_ELEMENT:
        if (instruction.operand < program->switch_count) {
            const sxml_bytecode_switch entry = program->switches[instruction.operand];
            write_atom(writer, entry.input);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" cases="));
            writer_put_unsigned(writer, entry.case_count);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" default=pc "));
            writer_put_unsigned(writer, entry.default_pc);
        }
        return;
    case SXML_BYTECODE_RAISE:
        if (instruction.operand < program->raise_count) {
            const sxml_ir_raise raise = program->raises[instruction.operand];
            if (raise.error_code.namespace_prefix.byte_count > 0) {
                writer_put_bytes(writer, raise.error_code.namespace_prefix);
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(":"));
            }
            writer_put_bytes(writer, raise.error_code.local_name);
            if (raise.description.byte_count > 0) {
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" "));
                write_quoted_preview(writer, raise.description);
            }
        }
        return;
    case SXML_BYTECODE_SEQUENCE:
        if (instruction.operand < program->atom_list_count) {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("("));
            write_atom_list(writer, program->atom_lists[instruction.operand]);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(")"));
        }
        return;
    case SXML_BYTECODE_BINARY:
        if (instruction.operand < program->binary_count) {
            const sxml_ir_binary binary = program->binaries[instruction.operand];
            writer_put_bytes(writer, binary_operator_name(binary.operator));
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("("));
            write_atom(writer, binary.left_operand);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", "));
            write_atom(writer, binary.right_operand);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(")"));
        }
        return;
    case SXML_BYTECODE_LOOKUP:
        if (instruction.operand < program->lookup_count) {
            const sxml_ir_lookup lookup = program->lookups[instruction.operand];
            write_atom(writer, lookup.value);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("?"));
            if (lookup.key.atom_kind == SXML_IR_ATOM_KIND_NONE) {
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("*"));
            } else {
                write_atom(writer, lookup.key);
            }
        }
        return;
    case SXML_BYTECODE_STEP:
        if (instruction.operand < program->step_count) {
            const sxml_ir_step step = program->steps[instruction.operand];
            write_atom(writer, step.origin);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" / "));
            writer_put_bytes(writer, axis_name(step.axis));
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("::"));
            write_type_name(writer, step.node_test);
        }
        return;
    case SXML_BYTECODE_CAST:
    case SXML_BYTECODE_CASTABLE:
        if (instruction.operand < program->cast_count) {
            const sxml_ir_cast cast = program->casts[instruction.operand];
            write_atom(writer, cast.value);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" as "));
            write_type_name(writer, cast.target_type);
            if (cast.allows_empty) {
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("?"));
            }
        }
        return;
    case SXML_BYTECODE_INSTANCE_OF:
    case SXML_BYTECODE_TREAT:
        if (instruction.operand < program->type_test_count) {
            const sxml_ir_type_test test = program->type_tests[instruction.operand];
            write_atom(writer, test.value);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" "));
            write_sequence_type_summary(writer, test.sequence_type);
        }
        return;
    case SXML_BYTECODE_COERCE:
        if (instruction.operand < program->coercion_count) {
            const sxml_ir_coercion coercion = program->coercions[instruction.operand];
            write_atom(writer, coercion.value);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" -> "));
            write_sequence_type_summary(writer, coercion.sequence_type);
        }
        return;
    case SXML_BYTECODE_MAP_CONSTRUCTOR:
        if (instruction.operand < program->map_constructor_count) {
            const sxml_ir_map_entry_list entries = program->map_constructors[instruction.operand];
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("entries="));
            writer_put_unsigned(writer, entries.map_entry_count);
        }
        return;
    case SXML_BYTECODE_ARRAY_CONSTRUCTOR:
        if (instruction.operand < program->array_constructor_count) {
            const sxml_ir_array_constructor array = program->array_constructors[instruction.operand];
            writer_put_bytes(writer, array.array_form == SXML_IR_ARRAY_FORM_SQUARE
                                         ? SXML_BYTE_VIEW_FROM_LITERAL("[")
                                         : SXML_BYTE_VIEW_FROM_LITERAL("array{"));
            write_atom_list(writer, array.members);
            writer_put_bytes(writer, array.array_form == SXML_IR_ARRAY_FORM_SQUARE
                                         ? SXML_BYTE_VIEW_FROM_LITERAL("]")
                                         : SXML_BYTE_VIEW_FROM_LITERAL("}"));
        }
        return;
    case SXML_BYTECODE_FUNCTION_REFERENCE:
        if (instruction.operand < program->function_reference_count) {
            const sxml_ir_function_reference reference =
                program->function_references[instruction.operand];
            write_function_target(writer, reference.target);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("#"));
            writer_put_unsigned(writer, reference.arity);
        }
        return;
    case SXML_BYTECODE_STATIC_CALL:
        if (instruction.operand < program->static_call_count) {
            const sxml_ir_static_call call = program->static_calls[instruction.operand].call;
            write_function_target(writer, call.target);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("("));
            write_atom_list(writer, call.arguments);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(")"));
        }
        return;
    case SXML_BYTECODE_DYNAMIC_CALL:
        if (instruction.operand < program->dynamic_call_count) {
            const sxml_ir_dynamic_call call = program->dynamic_calls[instruction.operand].call;
            write_atom(writer, call.function_item);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("("));
            write_atom_list(writer, call.arguments);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(")"));
        }
        return;
    case SXML_BYTECODE_MAP:
        if (instruction.operand < program->map_count) {
            const sxml_bytecode_map entry = program->maps[instruction.operand];
            write_atom(writer, entry.input);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" "));
            write_focus(writer, entry.focus);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" body=pc "));
            writer_put_unsigned(writer, entry.body_pc);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(".."));
            writer_put_unsigned(writer, entry.body_end_pc);
        }
        return;
    case SXML_BYTECODE_FILTER:
        if (instruction.operand < program->filter_count) {
            const sxml_bytecode_filter entry = program->filters[instruction.operand];
            write_atom(writer, entry.input);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" "));
            write_focus(writer, entry.focus);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" predicate=pc "));
            writer_put_unsigned(writer, entry.predicate_pc);
        }
        return;
    case SXML_BYTECODE_QUANTIFIED:
        if (instruction.operand < program->quantified_count) {
            const sxml_bytecode_quantified entry = program->quantifieds[instruction.operand];
            writer_put_bytes(writer, entry.quantifier == SXML_IR_QUANTIFIER_SOME
                                         ? SXML_BYTE_VIEW_FROM_LITERAL("some ")
                                         : SXML_BYTE_VIEW_FROM_LITERAL("every "));
            write_atom(writer, entry.input);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" var=r"));
            writer_put_unsigned(writer, entry.variable.value);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" cond=pc "));
            writer_put_unsigned(writer, entry.condition_pc);
        }
        return;
    case SXML_BYTECODE_SORT:
        if (instruction.operand < program->sort_count) {
            const sxml_bytecode_sort entry = program->sorts[instruction.operand];
            write_atom(writer, entry.input);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" keys="));
            writer_put_unsigned(writer, entry.sort_key_count);
        }
        return;
    case SXML_BYTECODE_TRY_CATCH:
        if (instruction.operand < program->try_catch_count) {
            const sxml_bytecode_try_catch entry = program->try_catches[instruction.operand];
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("body=pc "));
            writer_put_unsigned(writer, entry.body_pc);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" catches="));
            writer_put_unsigned(writer, entry.catch_clause_count);
            if (entry.finally_pc != 0) {
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" finally=pc "));
                writer_put_unsigned(writer, entry.finally_pc);
            }
        }
        return;
    case SXML_BYTECODE_CONSTRUCT_NODE:
        if (instruction.operand < program->node_count) {
            const sxml_bytecode_node entry = program->nodes[instruction.operand];
            writer_put_bytes(writer, node_constructor_name(entry.node_kind));
            if (entry.node_construction.name.atom_kind != SXML_IR_ATOM_KIND_NONE) {
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" name="));
                write_atom(writer, entry.node_construction.name);
            }
            if (entry.node_construction.value.atom_kind != SXML_IR_ATOM_KIND_NONE) {
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" value="));
                write_atom(writer, entry.node_construction.value);
            }
            if (entry.content_pc != 0) {
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" content=pc "));
                writer_put_unsigned(writer, entry.content_pc);
            }
        }
        return;
    case SXML_BYTECODE_APPLY_TEMPLATES:
        if (instruction.operand < program->apply_template_count) {
            const sxml_ir_apply_templates apply = program->apply_templates[instruction.operand];
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("select="));
            write_atom(writer, apply.select);
            if (apply.mode.value != 0) {
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" mode#"));
                writer_put_unsigned(writer, apply.mode.value);
            }
        }
        return;
    case SXML_BYTECODE_STREAM:
        if (instruction.operand > 0 && instruction.operand < program->stream_count) {
            const sxml_bytecode_stream entry = program->streams[instruction.operand];
            write_atom(writer, entry.stream.origin);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" / "));
            writer_put_bytes(writer, axis_name(entry.stream.axis));
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("::"));
            write_type_name(writer, entry.stream.node_test);
            if (entry.body_pc != 0) {
                writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" body=pc "));
                writer_put_unsigned(writer, entry.body_pc);
            }
        }
        return;
    case SXML_BYTECODE_MERGE:
        if (instruction.operand < program->merge_count) {
            const sxml_bytecode_merge entry = program->merges[instruction.operand];
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("streams="));
            writer_put_unsigned(writer, entry.merge_stream_count);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" body=pc "));
            writer_put_unsigned(writer, entry.body_pc);
        }
        return;
    case SXML_BYTECODE_DEFER_BIND:
        if (instruction.operand < program->defer_count) {
            const sxml_bytecode_defer entry = program->defers[instruction.operand];
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("bound=pc "));
            writer_put_unsigned(writer, entry.bound_pc);
        }
        return;
    case SXML_BYTECODE_TRY_PLAN:
        if (instruction.operand < program->plan_hook_count) {
            const sxml_bytecode_plan_hook hook = program->plan_hooks[instruction.operand];
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("skip=pc "));
            writer_put_unsigned(writer, hook.skip_pc);
        }
        return;
    }
}

static void write_instruction_text(disassembly_writer *writer,
                                   sxml_bytecode_instruction instruction) {
    if (instruction_writes_destination(instruction)) {
        if (instruction.destination == 0) {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("ret <- "));
        } else {
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("r"));
            writer_put_unsigned(writer, instruction.destination);
            writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" <- "));
        }
    }
    writer_put_bytes(writer, opcode_mnemonic(instruction.opcode));
    if ((instruction.flags & SXML_BYTECODE_FLAG_CONTENT) != 0) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(".content"));
    }
    if (instruction.opcode != SXML_BYTECODE_NOP) {
        writer_put_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" "));
        write_instruction_operands(writer, instruction);
    }
}

/* ----------------------------------------------------- TEXT emitter */

static void write_text_source_suffix(disassembly_writer *writer, sxml_byte_view source_name,
                                     sxml_ir_source_span source_span) {
    if (source_name.byte_count == 0 && source_span.line_number == 0) {
        return;
    }
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("  ; @"));
    if (source_name.byte_count > 0) {
        writer_put_raw_bytes(writer, source_name);
    } else {
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("<source>"));
    }
    if (source_span.line_number > 0) {
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(":"));
        writer_put_unsigned(writer, source_span.line_number);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(":"));
        writer_put_unsigned(writer, source_span.column_number);
    }
}

static void emit_text(disassembly_writer *writer, sxml_program_view view,
                      const sxml_program_disassembly_options *options) {
    sxml_program_description summary = {0};
    (void)sxml_program_describe(view, &summary);
    writer->escape_mode = SXML_WRITER_ESCAPE_NONE;

    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("; sxml bytecode (language="));
    writer_put_raw_bytes(writer, language_name(summary.language));
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", functions="));
    writer_put_unsigned(writer, summary.function_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", instructions="));
    writer_put_unsigned(writer, summary.instruction_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", constants="));
    writer_put_unsigned(writer, summary.constant_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", globals="));
    writer_put_unsigned(writer, summary.global_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", modules="));
    writer_put_unsigned(writer, summary.module_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", ir="));
    writer_put_raw_bytes(writer, summary.has_ir ? SXML_BYTE_VIEW_FROM_LITERAL("yes")
                                                : SXML_BYTE_VIEW_FROM_LITERAL("no"));
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(")\n"));

    if (!options->omit_constants && summary.constant_count > 0) {
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("; constants:\n"));
        for (uint32_t constant_index = 1U; constant_index <= summary.constant_count;
             constant_index += 1U) {
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(";   c"));
            writer_put_unsigned(writer, constant_index);
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" = "));
            write_constant_preview(writer, constant_index);
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
        }
    }

    if (summary.global_count > 0) {
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("; globals:\n"));
        for (uint32_t global_index = 1U; global_index <= summary.global_count; global_index += 1U) {
            const sxml_ir_global_variable global = writer->unit->global_variables[global_index];
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(";   g"));
            writer_put_unsigned(writer, global_index);
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" = $"));
            write_expanded_name(writer, global.variable_name);
            if (global.is_external) {
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" (external)"));
            }
            if (global.is_stylesheet_parameter) {
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" (param)"));
            }
            if (global.initializer.value != 0) {
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" init=fn#"));
                writer_put_unsigned(writer, global.initializer.value);
            }
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
        }
    }

    const uint32_t start_function =
        options->function_index != 0 ? options->function_index : 1U;
    const uint32_t end_function =
        options->function_index != 0 ? options->function_index : summary.function_count;

    for (uint32_t function_index = start_function; function_index <= end_function;
         function_index += 1U) {
        sxml_program_function_description function_description = {0};
        if (sxml_program_describe_function(view, function_index, &function_description) !=
            SXML_STATUS_OK) {
            continue;
        }
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\nfunction #"));
        writer_put_unsigned(writer, function_index);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" "));
        if (function_description.local_name.byte_count > 0) {
            if (function_description.namespace_uri.byte_count > 0) {
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("Q{"));
                writer_put_raw_bytes(writer, function_description.namespace_uri);
                writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("}"));
            }
            writer_put_raw_bytes(writer, function_description.local_name);
        } else if (function_description.is_main) {
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("<main>"));
        } else {
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("<anonymous>"));
        }
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" (params="));
        writer_put_unsigned(writer, function_description.parameter_count);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", slots="));
        writer_put_unsigned(writer, function_description.slot_count);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", entry="));
        writer_put_unsigned(writer, function_description.entry_pc);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(", count="));
        writer_put_unsigned(writer, function_description.instruction_count);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(")"));
        if (!options->omit_source_locations) {
            write_text_source_suffix(
                writer, function_description.source_name,
                (sxml_ir_source_span){.line_number = function_description.line_number,
                                      .column_number = function_description.column_number});
        }
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\n"));

        const uint32_t limit_pc =
            function_description.first_pc + function_description.instruction_count;
        for (uint32_t instruction_number = function_description.first_pc; instruction_number < limit_pc; instruction_number += 1U) {
            const sxml_bytecode_instruction instruction = writer->program->instructions[instruction_number];
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("  "));
            writer_put_padded_pc(writer, instruction_number);
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("  "));
            write_instruction_text(writer, instruction);
            if (!options->omit_constants && instruction.opcode == SXML_BYTECODE_LOAD_ATOM) {
                const sxml_ir_atom atom = sxml_bytecode_unpack_atom(instruction.operand);
                if (atom.atom_kind == SXML_IR_ATOM_KIND_CONSTANT) {
                    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("  ; "));
                    write_constant_preview(writer, atom.constant.value);
                }
            }
            if (!options->omit_source_locations) {
                const sxml_bytecode_span_entry span =
                    sxml_bytecode_lookup_span(writer->program, instruction_number);
                if (span.source_span.line_number > 0) {
                    write_text_source_suffix(writer, resolve_source_name(writer->unit, span.module_number),
                                             span.source_span);
                }
            }
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
        }
    }
}

/* ----------------------------------------------------- JSON emitter */

static void json_put_string(disassembly_writer *writer, sxml_byte_view value) {
    writer_put_raw_byte(writer, '"');
    writer->escape_mode = SXML_WRITER_ESCAPE_JSON;
    writer_put_bytes(writer, value);
    writer->escape_mode = SXML_WRITER_ESCAPE_NONE;
    writer_put_raw_byte(writer, '"');
}

static void json_put_key(disassembly_writer *writer, sxml_byte_view key) {
    json_put_string(writer, key);
    writer_put_raw_byte(writer, ':');
}

static void json_put_bool_text(disassembly_writer *writer, sxml_byte_view literal) {
    writer_put_raw_bytes(writer, literal);
}

static void json_put_source_field(disassembly_writer *writer, sxml_byte_view source_name,
                                  sxml_ir_source_span source_span) {
    if (source_name.byte_count == 0 && source_span.line_number == 0 &&
        source_span.column_number == 0) {
        return;
    }
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"source\":{\"name\":"));
    json_put_string(writer, source_name);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"line\":"));
    writer_put_unsigned(writer, source_span.line_number);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"column\":"));
    writer_put_unsigned(writer, source_span.column_number);
    writer_put_raw_byte(writer, '}');
}

static void emit_json(disassembly_writer *writer, sxml_program_view view,
                      const sxml_program_disassembly_options *options) {
    sxml_program_description summary = {0};
    (void)sxml_program_describe(view, &summary);
    writer->escape_mode = SXML_WRITER_ESCAPE_NONE;

    writer_put_raw_byte(writer, '{');
    json_put_key(writer, SXML_BYTE_VIEW_FROM_LITERAL("language"));
    json_put_string(writer, language_name(summary.language));
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"has_ir\":"));
    json_put_bool_text(writer, summary.has_ir ? SXML_BYTE_VIEW_FROM_LITERAL("true")
                                              : SXML_BYTE_VIEW_FROM_LITERAL("false"));
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"function_count\":"));
    writer_put_unsigned(writer, summary.function_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"instruction_count\":"));
    writer_put_unsigned(writer, summary.instruction_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"constant_count\":"));
    writer_put_unsigned(writer, summary.constant_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"global_count\":"));
    writer_put_unsigned(writer, summary.global_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"module_count\":"));
    writer_put_unsigned(writer, summary.module_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"span_count\":"));
    writer_put_unsigned(writer, summary.span_count);

    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"constants\":["));
    if (!options->omit_constants) {
        for (uint32_t constant_index = 1U; constant_index <= summary.constant_count;
             constant_index += 1U) {
            if (constant_index > 1U) {
                writer_put_raw_byte(writer, ',');
            }
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("{\"index\":"));
            writer_put_unsigned(writer, constant_index);
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"value\":\""));
            writer->escape_mode = SXML_WRITER_ESCAPE_JSON;
            write_constant_preview(writer, constant_index);
            writer->escape_mode = SXML_WRITER_ESCAPE_NONE;
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\"}"));
        }
    }
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("],\"globals\":["));
    for (uint32_t global_index = 1U; global_index <= summary.global_count; global_index += 1U) {
        if (global_index > 1U) {
            writer_put_raw_byte(writer, ',');
        }
        const sxml_ir_global_variable global = writer->unit->global_variables[global_index];
        const resolved_name_views name = resolve_expanded_name(writer->name_pool, global.variable_name);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("{\"index\":"));
        writer_put_unsigned(writer, global_index);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"namespace_uri\":"));
        json_put_string(writer, name.namespace_uri);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"local_name\":"));
        json_put_string(writer, name.local_name);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"external\":"));
        json_put_bool_text(writer, global.is_external ? SXML_BYTE_VIEW_FROM_LITERAL("true")
                                                      : SXML_BYTE_VIEW_FROM_LITERAL("false"));
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"stylesheet_parameter\":"));
        json_put_bool_text(writer, global.is_stylesheet_parameter
                                       ? SXML_BYTE_VIEW_FROM_LITERAL("true")
                                       : SXML_BYTE_VIEW_FROM_LITERAL("false"));
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"initializer_function\":"));
        writer_put_unsigned(writer, global.initializer.value);
        writer_put_raw_byte(writer, '}');
    }

    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("],\"modules\":["));
    for (uint32_t module_index = 1U; module_index <= summary.module_count; module_index += 1U) {
        if (module_index > 1U) {
            writer_put_raw_byte(writer, ',');
        }
        const sxml_ir_module module = writer->unit->modules[module_index];
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("{\"index\":"));
        writer_put_unsigned(writer, module_index);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"source_name\":"));
        json_put_string(writer, module.source_name);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"static_base_uri\":"));
        json_put_string(writer, module.static_base_uri);
        writer_put_raw_byte(writer, '}');
    }

    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("],\"functions\":["));
    const uint32_t start_function =
        options->function_index != 0 ? options->function_index : 1U;
    const uint32_t end_function =
        options->function_index != 0 ? options->function_index : summary.function_count;

    bool wrote_function = false;
    for (uint32_t function_index = start_function; function_index <= end_function;
         function_index += 1U) {
        sxml_program_function_description function_description = {0};
        if (sxml_program_describe_function(view, function_index, &function_description) !=
            SXML_STATUS_OK) {
            continue;
        }
        if (wrote_function) {
            writer_put_raw_byte(writer, ',');
        }
        wrote_function = true;
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("{\"index\":"));
        writer_put_unsigned(writer, function_description.function_index);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"is_main\":"));
        json_put_bool_text(writer, function_description.is_main
                                       ? SXML_BYTE_VIEW_FROM_LITERAL("true")
                                       : SXML_BYTE_VIEW_FROM_LITERAL("false"));
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"namespace_uri\":"));
        json_put_string(writer, function_description.namespace_uri);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"local_name\":"));
        json_put_string(writer, function_description.local_name);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"parameter_count\":"));
        writer_put_unsigned(writer, function_description.parameter_count);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"slot_count\":"));
        writer_put_unsigned(writer, function_description.slot_count);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"entry_pc\":"));
        writer_put_unsigned(writer, function_description.entry_pc);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"first_pc\":"));
        writer_put_unsigned(writer, function_description.first_pc);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"instruction_count\":"));
        writer_put_unsigned(writer, function_description.instruction_count);
        if (!options->omit_source_locations) {
            json_put_source_field(
                writer, function_description.source_name,
                (sxml_ir_source_span){.line_number = function_description.line_number,
                                      .column_number = function_description.column_number});
        }
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"instructions\":["));
        const uint32_t limit_pc =
            function_description.first_pc + function_description.instruction_count;
        for (uint32_t instruction_number = function_description.first_pc; instruction_number < limit_pc; instruction_number += 1U) {
            if (instruction_number > function_description.first_pc) {
                writer_put_raw_byte(writer, ',');
            }
            const sxml_bytecode_instruction instruction = writer->program->instructions[instruction_number];
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("{\"pc\":"));
            writer_put_unsigned(writer, instruction_number);
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"opcode\":"));
            writer_put_unsigned(writer, instruction.opcode);
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"mnemonic\":"));
            json_put_string(writer, opcode_mnemonic(instruction.opcode));
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"flags\":"));
            writer_put_unsigned(writer, instruction.flags);
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"destination\":"));
            writer_put_unsigned(writer, instruction.destination);
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"operand\":"));
            writer_put_unsigned(writer, instruction.operand);
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"branch_target_pc\":"));
            writer_put_unsigned(writer, instruction_branch_target(writer->program, instruction));
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(",\"operands\":\""));
            writer->escape_mode = SXML_WRITER_ESCAPE_JSON;
            write_instruction_operands(writer, instruction);
            writer->escape_mode = SXML_WRITER_ESCAPE_NONE;
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("\",\"text\":\""));
            writer->escape_mode = SXML_WRITER_ESCAPE_JSON;
            write_instruction_text(writer, instruction);
            writer->escape_mode = SXML_WRITER_ESCAPE_NONE;
            writer_put_raw_byte(writer, '"');
            if (!options->omit_source_locations) {
                const sxml_bytecode_span_entry span =
                    sxml_bytecode_lookup_span(writer->program, instruction_number);
                if (span.source_span.line_number > 0) {
                    json_put_source_field(
                        writer, resolve_source_name(writer->unit, span.module_number),
                        span.source_span);
                }
            }
            writer_put_raw_byte(writer, '}');
        }
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("]}"));
    }
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("]}\n"));
}

/* ------------------------------------------------------ XML emitter */

static void xml_put_attribute(disassembly_writer *writer, sxml_byte_view name,
                              sxml_byte_view value) {
    writer_put_raw_byte(writer, ' ');
    writer_put_raw_bytes(writer, name);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("=\""));
    writer->escape_mode = SXML_WRITER_ESCAPE_XML;
    writer_put_bytes(writer, value);
    writer->escape_mode = SXML_WRITER_ESCAPE_NONE;
    writer_put_raw_byte(writer, '"');
}

static void xml_put_unsigned_attribute(disassembly_writer *writer, sxml_byte_view name,
                                       uint64_t value) {
    writer_put_raw_byte(writer, ' ');
    writer_put_raw_bytes(writer, name);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("=\""));
    writer_put_unsigned(writer, value);
    writer_put_raw_byte(writer, '"');
}

static void xml_put_source_attributes(disassembly_writer *writer, sxml_byte_view source_name,
                                      sxml_ir_source_span source_span) {
    if (source_name.byte_count > 0) {
        xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("source-name"), source_name);
    }
    if (source_span.line_number > 0) {
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("line"),
                                   source_span.line_number);
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("column"),
                                   source_span.column_number);
    }
}

static void emit_xml(disassembly_writer *writer, sxml_program_view view,
                     const sxml_program_disassembly_options *options) {
    sxml_program_description summary = {0};
    (void)sxml_program_describe(view, &summary);
    writer->escape_mode = SXML_WRITER_ESCAPE_NONE;

    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("<sxml-program"));
    xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("language"),
                      language_name(summary.language));
    xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("has-ir"),
                      summary.has_ir ? SXML_BYTE_VIEW_FROM_LITERAL("true")
                                     : SXML_BYTE_VIEW_FROM_LITERAL("false"));
    xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("function-count"),
                               summary.function_count);
    xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("instruction-count"),
                               summary.instruction_count);
    xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("constant-count"),
                               summary.constant_count);
    xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("global-count"),
                               summary.global_count);
    xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("module-count"),
                               summary.module_count);
    xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("span-count"),
                               summary.span_count);
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(">\n  <constants>\n"));

    if (!options->omit_constants) {
        for (uint32_t constant_index = 1U; constant_index <= summary.constant_count;
             constant_index += 1U) {
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("    <constant"));
            xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("index"),
                                       constant_index);
            writer_put_raw_byte(writer, '>');
            writer->escape_mode = SXML_WRITER_ESCAPE_XML;
            write_constant_preview(writer, constant_index);
            writer->escape_mode = SXML_WRITER_ESCAPE_NONE;
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("</constant>\n"));
        }
    }

    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("  </constants>\n  <globals>\n"));
    for (uint32_t global_index = 1U; global_index <= summary.global_count; global_index += 1U) {
        const sxml_ir_global_variable global = writer->unit->global_variables[global_index];
        const resolved_name_views name =
            resolve_expanded_name(writer->name_pool, global.variable_name);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("    <global"));
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("index"), global_index);
        xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("namespace-uri"), name.namespace_uri);
        xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("local-name"), name.local_name);
        xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("external"),
                          global.is_external ? SXML_BYTE_VIEW_FROM_LITERAL("true")
                                             : SXML_BYTE_VIEW_FROM_LITERAL("false"));
        xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("stylesheet-parameter"),
                          global.is_stylesheet_parameter ? SXML_BYTE_VIEW_FROM_LITERAL("true")
                                                         : SXML_BYTE_VIEW_FROM_LITERAL("false"));
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("initializer-function"),
                                   global.initializer.value);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("/>\n"));
    }

    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("  </globals>\n  <modules>\n"));
    for (uint32_t module_index = 1U; module_index <= summary.module_count; module_index += 1U) {
        const sxml_ir_module module = writer->unit->modules[module_index];
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("    <module"));
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("index"), module_index);
        xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("source-name"), module.source_name);
        xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("static-base-uri"),
                          module.static_base_uri);
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("/>\n"));
    }

    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("  </modules>\n  <functions>\n"));
    const uint32_t start_function =
        options->function_index != 0 ? options->function_index : 1U;
    const uint32_t end_function =
        options->function_index != 0 ? options->function_index : summary.function_count;

    for (uint32_t function_index = start_function; function_index <= end_function;
         function_index += 1U) {
        sxml_program_function_description function_description = {0};
        if (sxml_program_describe_function(view, function_index, &function_description) !=
            SXML_STATUS_OK) {
            continue;
        }
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("    <function"));
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("index"),
                                   function_description.function_index);
        xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("main"),
                          function_description.is_main ? SXML_BYTE_VIEW_FROM_LITERAL("true")
                                                       : SXML_BYTE_VIEW_FROM_LITERAL("false"));
        xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("namespace-uri"),
                          function_description.namespace_uri);
        xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("local-name"),
                          function_description.local_name);
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("parameter-count"),
                                   function_description.parameter_count);
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("slot-count"),
                                   function_description.slot_count);
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("entry-pc"),
                                   function_description.entry_pc);
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("first-pc"),
                                   function_description.first_pc);
        xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("instruction-count"),
                                   function_description.instruction_count);
        if (!options->omit_source_locations) {
            xml_put_source_attributes(
                writer, function_description.source_name,
                (sxml_ir_source_span){.line_number = function_description.line_number,
                                      .column_number = function_description.column_number});
        }
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(">\n"));

        const uint32_t limit_pc =
            function_description.first_pc + function_description.instruction_count;
        for (uint32_t instruction_number = function_description.first_pc; instruction_number < limit_pc; instruction_number += 1U) {
            const sxml_bytecode_instruction instruction = writer->program->instructions[instruction_number];
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("      <instruction"));
            xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("pc"), instruction_number);
            xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("opcode"),
                                       instruction.opcode);
            xml_put_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("mnemonic"),
                              opcode_mnemonic(instruction.opcode));
            xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("flags"),
                                       instruction.flags);
            xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("destination"),
                                       instruction.destination);
            xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("operand"),
                                       instruction.operand);
            xml_put_unsigned_attribute(writer, SXML_BYTE_VIEW_FROM_LITERAL("branch-target-pc"),
                                       instruction_branch_target(writer->program, instruction));
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL(" operands=\""));
            writer->escape_mode = SXML_WRITER_ESCAPE_XML;
            write_instruction_operands(writer, instruction);
            writer->escape_mode = SXML_WRITER_ESCAPE_NONE;
            writer_put_raw_byte(writer, '"');
            if (!options->omit_source_locations) {
                const sxml_bytecode_span_entry span =
                    sxml_bytecode_lookup_span(writer->program, instruction_number);
                if (span.source_span.line_number > 0) {
                    xml_put_source_attributes(
                        writer, resolve_source_name(writer->unit, span.module_number),
                        span.source_span);
                }
            }
            writer_put_raw_byte(writer, '>');
            writer->escape_mode = SXML_WRITER_ESCAPE_XML;
            write_instruction_text(writer, instruction);
            writer->escape_mode = SXML_WRITER_ESCAPE_NONE;
            writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("</instruction>\n"));
        }
        writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("    </function>\n"));
    }
    writer_put_raw_bytes(writer, SXML_BYTE_VIEW_FROM_LITERAL("  </functions>\n</sxml-program>\n"));
}

/* --------------------------------------------- Public stream entries */

static void writer_initialize(disassembly_writer *writer, const sxml_ir_unit *unit,
                              sxml_output_stream output_stream) {
    memset(writer, 0, sizeof(*writer));
    writer->output_stream = output_stream;
    writer->unit = unit;
    writer->program = unit->bytecode;
    writer->name_pool =
        unit->item_heap != NULL ? sxml_item_heap_get_name_pool(unit->item_heap) : NULL;
    writer->type_registry =
        unit->item_heap != NULL ? sxml_item_heap_get_type_registry(unit->item_heap) : NULL;
    writer->escape_mode = SXML_WRITER_ESCAPE_NONE;
    writer->status = SXML_STATUS_OK;
}

sxml_status sxml_program_disassemble(sxml_program_view view,
                                     const sxml_program_disassembly_options *options,
                                     sxml_output_stream output_stream) {
    if (output_stream.operations == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_ir_unit *unit = resolve_unit(view);
    if (unit == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_program_disassembly_options defaults = {0};
    const sxml_program_disassembly_options *effective = options != NULL ? options : &defaults;
    if (effective->function_index != 0 && effective->function_index >= unit->bytecode->function_count) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }

    disassembly_writer writer;
    writer_initialize(&writer, unit, output_stream);
    switch (effective->format) {
    case SXML_PROGRAM_DISASSEMBLY_FORMAT_TEXT:
        emit_text(&writer, view, effective);
        break;
    case SXML_PROGRAM_DISASSEMBLY_FORMAT_JSON:
        emit_json(&writer, view, effective);
        break;
    case SXML_PROGRAM_DISASSEMBLY_FORMAT_XML:
        emit_xml(&writer, view, effective);
        break;
    default:
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    writer_flush(&writer);
    return writer.status;
}

sxml_status sxml_program_disassemble_instruction(sxml_program_view view, uint32_t instruction_number,
                                                 sxml_output_stream output_stream) {
    if (output_stream.operations == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_ir_unit *unit = resolve_unit(view);
    if (unit == NULL || instruction_number == 0 || instruction_number >= unit->bytecode->instruction_count) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    disassembly_writer writer;
    writer_initialize(&writer, unit, output_stream);
    write_instruction_text(&writer, unit->bytecode->instructions[instruction_number]);
    writer_flush(&writer);
    return writer.status;
}
