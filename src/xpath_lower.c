/*
 * Lowering of XPath 4.0 to the shared IR, and compilation
 * (src/xpath_static_internal.h; src/ir_internal.h documents the IR each
 * construct lowers to; docs/DECISIONS.md, D46, D55, D63).
 *
 * Golden file: src/memory.c; the frame machine follows the iterative
 * walks of src/xpath_parse.c.
 *
 * Administrative normal form. Every operand of an IR expression is an
 * atom, so an operand that is not a literal, a variable or the focus is
 * computed first and bound by LET. A sxml_xpath_lowering_block collects those LETs
 * while one expression is lowered: binding appends a LET whose body is
 * filled later (the next LET, or the block's result), so the LET chain
 * nests in evaluation order. Branches, loop bodies and function bodies are
 * blocks of their own.
 *
 * No recursion (D71). Lowering is a machine of frames in allocator memory
 * (see "The machine" below): nesting costs heap, bounded by
 * maximum_expression_depth, and the C stack stays the same however deep
 * the expression is.
 *
 * Chains. The grammar makes binary operators, paths, filters, lookups,
 * dynamic calls and arrows left-recursive (D29), so "1 + 2 + ... + 1000"
 * is an AST a thousand nodes deep along its left operands. Lowering walks
 * such a spine in a loop: down to its first operand, then up through the
 * parent links, so a chain costs one frame however long it is, and its
 * links do not count against maximum_expression_depth.
 *
 * Variables. A variable scope holds (name, function level, atom) entries,
 * innermost last. An inline function reads variables of enclosing
 * functions through captured slots (D38, D46): before its body is lowered,
 * its free variables are found by walking its AST (iteratively, through
 * the AST's parent links), and each becomes a slot after the parameters,
 * captured from the enclosing frame. Global (external) variables read
 * inside a function are captured the same way (src/evaluator_internal.h,
 * "Globals").
 *
 * The focus. Each IR function has a current focus: absent in an inline
 * function body (reading it lowers to a RAISE of XPDY0002, XPath 4.0,
 * section 4.5.6), slots bound by the main function, MAP or FILTER (made on
 * first read, so a part of the focus nobody reads stays 0), or fixed (the
 * argument of a focus function and the value of "->", with position and
 * size 1).
 *
 * The seam (src/xpath_lower_internal.h, D103). The machine, the lowerer
 * and the building blocks above are shared with lowering parts: files of
 * XQuery and XSLT that lower kinds of their own (or the core's, for their
 * language) and are found by CMake's glob. call_expression looks for a
 * part's rule before the core's procedures and leaves. The embedding
 * entry lowers an XPath AST inside a caller's scope; sxml_xpath_lower
 * itself lowers its main function through it.
 */
#include "register_plan_internal.h"
#include "xpath_lower_internal.h"

#include "decimal_internal.h"
#include "evaluator_machine_internal.h"
#include "full_text_internal.h"
#include "operator_internal.h"
#include "optional_feature_internal.h"
#include "ir_pass_internal.h"
#include "schema_scope_internal.h"
#include "xml_internal.h"
#include "xpath_compatibility_internal.h"

#include <math.h>
#include <stdalign.h>
#include <string.h>

/* ---------------------------------------------------------------- Errors */

/* code_and_description is "CODE description": an eight-character error
   code, a space and the description, static text. */
sxml_status sxml_xpath_lowerer_report_static_error(const sxml_xpath_lowerer *state,
                                       sxml_ast_node_index node,
                                       sxml_byte_view code_and_description) {
    return sxml_xpath_report_static_error(
        &(sxml_xpath_static_error){
            .ast = state->ast,
            .node = node,
            .code_local_name = {.bytes = code_and_description.bytes,
                                .byte_count = 8},
            .description = {.bytes = code_and_description.bytes + 9,
                            .byte_count = code_and_description.byte_count - 9}},
        state->error_record);
}

sxml_status sxml_xpath_lowerer_report_unsupported(const sxml_xpath_lowerer *state,
                                      sxml_ast_node_index node,
                                      sxml_byte_view description) {
    if (state->error_record != NULL) {
        state->error_record->diagnostic = (sxml_diagnostic){
            .description = description,
            .location = sxml_ast_get_source_location(state->ast, node)};
    }
    return SXML_STATUS_UNSUPPORTED_FEATURE;
}

/* ------------------------------------------------------------- AST reads */

static const sxml_ast_node *node_of(const sxml_xpath_lowerer *state,
                                    sxml_ast_node_index node) {
    return sxml_ast_get_node(state->ast, node);
}

static sxml_ast_node_index child_of(const sxml_xpath_lowerer *state,
                                    sxml_ast_node_index parent,
                                    sxml_ast_field field) {
    return sxml_ast_find_child(
        state->ast, (sxml_ast_child_query){.parent = parent, .field = field});
}

static sxml_ast_node_index next_of(const sxml_xpath_lowerer *state,
                                   sxml_ast_node_index node) {
    return sxml_ast_find_next_with_same_field(state->ast, node);
}

static sxml_byte_view text_of(const sxml_xpath_lowerer *state, sxml_ast_node_index node) {
    return sxml_ast_get_text(state->ast, node_of(state, node)->payload.text);
}

static sxml_ir_source_span span_of(const sxml_xpath_lowerer *state,
                                   sxml_ast_node_index node) {
    if (state->ast == NULL) {
        /* A procedure without an AST (XSLT instructions before any
           embedding): no span. */
        return (sxml_ir_source_span){.line_number = 0};
    }
    const sxml_ast_source_span span = node_of(state, node)->source_span;
    return (sxml_ir_source_span){.byte_offset = span.byte_offset,
                                 .byte_count = span.byte_count,
                                 .line_number = span.line_number,
                                 .column_number = span.column_number};
}

/* ------------------------------------------------------------ Memory */

sxml_status
sxml_xpath_lowerer_allocate_scratch(const sxml_xpath_lowerer *state,
                                    sxml_xpath_lowering_scratch_request request,
                                    void **memory) {
    /* At least one element, so that a successful call never gives NULL
       and code indexing the array needs no special case for none. */
    const size_t element_count =
        request.element_count == 0 ? 1 : request.element_count;
    size_t byte_count = 0;
    sxml_status status =
        sxml_size_multiply(element_count, request.element_size, &byte_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_allocator_allocate(
        state->allocator,
        (sxml_allocation_request){.byte_count = byte_count,
                                  .alignment = request.element_alignment},
        memory);
}

void sxml_xpath_lowerer_release_scratch(const sxml_xpath_lowerer *state, void *memory) {
    sxml_allocator_release(state->allocator, memory);
}

/* ---------------------------------------------------------- Expressions */

sxml_status
sxml_xpath_lowerer_add_expression(sxml_xpath_lowerer *state,
                                  sxml_xpath_lowering_expression_to_add request,
                                  sxml_ir_expression_index *index) {
    request.expression.source_span = span_of(state, request.node);
    return sxml_ir_unit_add_expression(state->unit, &request.expression,
                                       index);
}

sxml_status sxml_xpath_lowerer_add_slot(sxml_xpath_lowerer *state, sxml_ir_slot *slot) {
    if (state->function->slot_count == UINT32_MAX - 1U) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    state->function->slot_count += 1;
    *slot = (sxml_ir_slot){.value = state->function->slot_count};
    return SXML_STATUS_OK;
}

static sxml_ir_atom constant_atom(sxml_ir_constant_index constant) {
    return (sxml_ir_atom){.atom_kind = SXML_IR_ATOM_KIND_CONSTANT,
                          .constant = constant};
}

/* Sets the body of a LET whose body is still 0. */
static sxml_status set_let_body(sxml_xpath_lowerer *state, sxml_ir_expression_index let,
                                sxml_ir_expression_index body) {
    sxml_ir_expression_replacement replacement = {
        .index = let,
        .expression = *sxml_ir_unit_get_expression(state->unit, let)};
    replacement.expression.let.body = body;
    return sxml_ir_unit_replace_expression(state->unit, &replacement);
}

/* A value to bind in a block: appends "LET $new := expression". */
typedef struct binding_request {
    sxml_xpath_lowering_block *block;
    sxml_ir_expression_index expression;
} binding_request;

static sxml_status bind_in_block(sxml_xpath_lowerer *state, binding_request request,
                                 sxml_ir_atom *atom) {
    const sxml_ir_expression *bound =
        sxml_ir_unit_get_expression(state->unit, request.expression);
    if (bound->expression_kind == SXML_IR_EXPRESSION_KIND_ATOM) {
        /* An atom needs no slot of its own. */
        *atom = bound->atom;
        return SXML_STATUS_OK;
    }
    const sxml_ir_source_span span = bound->source_span;
    sxml_ir_slot slot = {0};
    sxml_status status = sxml_xpath_lowerer_add_slot(state, &slot);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_ir_expression_index let = {0};
    status = sxml_ir_unit_add_expression(
        state->unit,
        &(sxml_ir_expression){.expression_kind = SXML_IR_EXPRESSION_KIND_LET,
                              .source_span = span,
                              .let = {.variable = slot,
                                      .bound_expression = request.expression,
                                      .body = {.value = 0}}},
        &let);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_xpath_lowering_block *block = request.block;
    if (block->open_let.value != 0) {
        status = set_let_body(state, block->open_let, let);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    } else {
        block->first = let;
    }
    block->open_let = let;
    *atom = sxml_ir_slot_atom(slot);
    return SXML_STATUS_OK;
}

sxml_status
sxml_xpath_lowerer_finish_block(sxml_xpath_lowerer *state,
                                sxml_xpath_lowering_block_result request,
                                sxml_ir_expression_index *expression) {
    if (request.block.open_let.value == 0) {
        *expression = request.result;
        return SXML_STATUS_OK;
    }
    sxml_status status =
        set_let_body(state, request.block.open_let, request.result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *expression = request.block.first;
    return SXML_STATUS_OK;
}

typedef struct atom_at {
    sxml_ast_node_index node;
    sxml_ir_atom atom;
} atom_at;

static sxml_status add_atom_expression(sxml_xpath_lowerer *state, atom_at request,
                                       sxml_ir_expression_index *expression) {
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = request.node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_ATOM,
                           .atom = request.atom}},
        expression);
}

sxml_status sxml_xpath_lowerer_mark_content_let(sxml_xpath_lowerer *state,
                                                sxml_xpath_lowering_content_item item,
                                                sxml_xpath_lowering_content_mark *mark) {
    const sxml_ir_expression_index let = item.block->open_let;
    if (let.value != 0 && let.value > item.open_let_before.value &&
        item.atom.atom_kind == SXML_IR_ATOM_KIND_SLOT) {
        sxml_ir_expression_replacement replacement = {
            .index = let, .expression = *sxml_ir_unit_get_expression(state->unit, let)};
        if (replacement.expression.let.variable.value == item.atom.slot.value) {
            replacement.expression.let.is_content = true;
            mark->goes_on = true;
            return sxml_ir_unit_replace_expression(state->unit, &replacement);
        }
    }
    /* The empty sequence delivers nothing, wherever it is. */
    mark->goes_on = item.atom.atom_kind == SXML_IR_ATOM_KIND_CONSTANT &&
                    sxml_sequence_get_representation(sxml_ir_unit_get_constant(
                        state->unit, item.atom.constant)) == SXML_SEQUENCE_REPRESENTATION_EMPTY;
    return SXML_STATUS_OK;
}

sxml_status
sxml_xpath_lowerer_add_empty_sequence(sxml_xpath_lowerer *state,
                                      sxml_ast_node_index node,
                                      sxml_ir_expression_index *expression) {
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_SEQUENCE,
                           .sequence = {.first_atom_index = 0,
                                        .atom_count = 0}}},
        expression);
}

/* ------------------------------------------------------------ Constants */

/* Adds item, owned, as a constant; the item is released either way. */
sxml_status sxml_xpath_lowerer_add_item_constant(sxml_xpath_lowerer *state,
                                                 sxml_item item,
                                                 sxml_ir_atom *atom) {
    const sxml_sequence value = sxml_sequence_from_item(item);
    sxml_ir_constant_index constant = {0};
    sxml_status status =
        sxml_ir_unit_add_constant(state->unit, value, &constant);
    sxml_sequence_release(value);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *atom = constant_atom(constant);
    return SXML_STATUS_OK;
}

typedef enum shared_constant {
    SXML_LOWERING_SHARED_CONSTANT_TRUE,
    SXML_LOWERING_SHARED_CONSTANT_FALSE,
    SXML_LOWERING_SHARED_CONSTANT_ONE,
} shared_constant;

static sxml_status get_shared_constant(sxml_xpath_lowerer *state, shared_constant which,
                                       sxml_ir_atom *atom) {
    sxml_ir_constant_index *cached = NULL;
    sxml_item item = {0};
    switch (which) {
    case SXML_LOWERING_SHARED_CONSTANT_TRUE:
        cached = &state->true_constant;
        item = sxml_atomic_item_true();
        break;
    case SXML_LOWERING_SHARED_CONSTANT_FALSE:
        cached = &state->false_constant;
        item = sxml_atomic_item_false();
        break;
    case SXML_LOWERING_SHARED_CONSTANT_ONE:
        cached = &state->one_constant;
        item = sxml_atomic_item_from_integer(1);
        break;
    }
    if (cached->value != 0) {
        *atom = constant_atom(*cached);
        return SXML_STATUS_OK;
    }
    sxml_ir_atom new_atom = {0};
    sxml_status status = sxml_xpath_lowerer_add_item_constant(state, item, &new_atom);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *cached = new_atom.constant;
    *atom = new_atom;
    return SXML_STATUS_OK;
}

typedef struct atomic_constant {
    sxml_type_identifier type;
    sxml_atomic_datum datum;
} atomic_constant;

static sxml_status add_atomic_constant(sxml_xpath_lowerer *state, atomic_constant request,
                                       sxml_ir_atom *atom) {
    sxml_item item = {0};
    sxml_status status = sxml_atomic_item_make(
        state->item_heap,
        &(sxml_atomic_item_request){.type = request.type,
                                    .datum = request.datum},
        &item);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_add_item_constant(state, item, atom);
}

sxml_status sxml_xpath_lowerer_add_string_constant(sxml_xpath_lowerer *state,
                                                   sxml_byte_view text,
                                                   sxml_ir_atom *atom) {
    sxml_string string = {0};
    sxml_status status = sxml_string_from_utf8(text, &string);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return add_atomic_constant(
        state,
        (atomic_constant){
            .type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
            .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                      .datum_details = {.string = string}}},
        atom);
}

/* Decimal digits of an unsigned integer written in base 2, 10 or 16, as
   the canonical text xs:integer cells take (D36). */
typedef struct integer_digits {
    sxml_byte_view digits;
    uint32_t base;
} integer_digits;

static uint32_t digit_value(uint8_t digit) {
    if (digit >= '0' && digit <= '9') {
        return (uint32_t)(digit - '0');
    }
    if (digit >= 'a' && digit <= 'f') {
        return (uint32_t)(digit - 'a') + 10U;
    }
    return (uint32_t)(digit - 'A') + 10U;
}

/* An integer literal (XPath 4.0, A.3.1, IntegerLiteral, HexIntegerLiteral,
   BinaryIntegerLiteral): inline when it fits int64_t, otherwise a
   decimal cell (D36). */
static sxml_status add_integer_constant(sxml_xpath_lowerer *state, integer_digits request,
                                        sxml_ir_atom *atom) {
    uint64_t value = 0;
    bool fits = true;
    for (size_t digit_index = 0; digit_index < request.digits.byte_count;
         digit_index += 1) {
        const uint32_t digit = digit_value(request.digits.bytes[digit_index]);
        if (value > ((uint64_t)INT64_MAX - digit) / request.base) {
            fits = false;
            break;
        }
        value = value * request.base + digit;
    }
    if (fits) {
        return sxml_xpath_lowerer_add_item_constant(
            state, sxml_atomic_item_from_integer((int64_t)value), atom);
    }
    /* Convert to decimal digits: each input digit multiplies the decimal
       digits so far by the base; base 10 is already decimal. A literal
       of n digits in base b has at most n * log10(b) + 1 < 2n + 1 decimal
       digits. */
    sxml_byte_view decimal_text = request.digits;
    void *memory = NULL;
    if (request.base != 10) {
        size_t capacity = 0;
        sxml_status status =
            sxml_size_multiply(request.digits.byte_count, 2, &capacity);
        if (status == SXML_STATUS_OK) {
            status = sxml_size_add(capacity, 1, &capacity);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_allocate_scratch(
                state,
                (sxml_xpath_lowering_scratch_request){.element_count = capacity,
                                  .element_size = 1,
                                  .element_alignment = 1},
                &memory);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        uint8_t *digits = memory;
        /* digits[0 .. digit_count) holds the value, least significant
           first. */
        size_t digit_count = 1;
        digits[0] = 0;
        for (size_t input_index = 0; input_index < request.digits.byte_count;
             input_index += 1) {
            uint32_t carry = digit_value(request.digits.bytes[input_index]);
            for (size_t digit_index = 0; digit_index < digit_count;
                 digit_index += 1) {
                const uint32_t product =
                    (uint32_t)digits[digit_index] * request.base + carry;
                digits[digit_index] = (uint8_t)(product % 10U);
                carry = product / 10U;
            }
            while (carry > 0) {
                digits[digit_count] = (uint8_t)(carry % 10U);
                digit_count += 1;
                carry /= 10U;
            }
        }
        for (size_t digit_index = 0; digit_index < digit_count / 2;
             digit_index += 1) {
            const uint8_t swapped = digits[digit_index];
            digits[digit_index] = digits[digit_count - 1 - digit_index];
            digits[digit_count - 1 - digit_index] = swapped;
        }
        for (size_t digit_index = 0; digit_index < digit_count;
             digit_index += 1) {
            digits[digit_index] = (uint8_t)('0' + digits[digit_index]);
        }
        decimal_text = (sxml_byte_view){.bytes = digits,
                                        .byte_count = digit_count};
    }
    sxml_status status = add_atomic_constant(
        state,
        (atomic_constant){
            .type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
            .datum = {.datum_kind = SXML_DATUM_KIND_DECIMAL,
                      .datum_details = {.decimal_text = decimal_text}}},
        atom);
    sxml_xpath_lowerer_release_scratch(state, memory);
    return status;
}

/*
 * A double literal (XPath 4.0, A.3.1, DoubleLiteral): the significant
 * digits of the mantissa and a power of ten are written as xs:decimal text
 * and converted with one correct rounding (D57). Values whose magnitude is
 * beyond the double range need no text: they are infinity or zero.
 */
#define DOUBLE_DIGIT_RANGE 400

static sxml_status add_double_constant(sxml_xpath_lowerer *state, sxml_byte_view text,
                                       sxml_ir_atom *atom) {
    size_t exponent_index = 0;
    while (exponent_index < text.byte_count &&
           text.bytes[exponent_index] != 'e' &&
           text.bytes[exponent_index] != 'E') {
        exponent_index += 1;
    }
    /* The exponent, saturated: beyond the digit range it makes zero or
       infinity anyway. */
    int64_t exponent = 0;
    bool is_negative_exponent = false;
    for (size_t byte_index = exponent_index + 1; byte_index < text.byte_count;
         byte_index += 1) {
        const uint8_t byte = text.bytes[byte_index];
        if (byte == '-') {
            is_negative_exponent = true;
        } else if (byte >= '0' && byte <= '9' && exponent < 1000000) {
            exponent = exponent * 10 + (int64_t)(byte - '0');
        }
    }
    if (is_negative_exponent) {
        exponent = -exponent;
    }
    /* value = (significant digits) * 10^scale */
    size_t digit_count = 0;
    int64_t scale = exponent;
    bool is_after_point = false;
    for (size_t byte_index = 0; byte_index < exponent_index; byte_index += 1) {
        const uint8_t byte = text.bytes[byte_index];
        if (byte == '.') {
            is_after_point = true;
            continue;
        }
        if (byte != '0' || digit_count > 0) {
            digit_count += 1;
        }
        if (is_after_point) {
            scale -= 1;
        }
    }
    const int64_t magnitude = (int64_t)digit_count + scale;
    double double_number = 0.0;
    if (digit_count > 0 && magnitude > DOUBLE_DIGIT_RANGE) {
        double_number = INFINITY;
    } else if (digit_count > 0 && magnitude >= -DOUBLE_DIGIT_RANGE) {
        const size_t zero_count = scale >= 0 ? (size_t)scale : (size_t)(-scale);
        const size_t capacity = digit_count + zero_count + 3;
        void *memory = NULL;
        sxml_status status = sxml_xpath_lowerer_allocate_scratch(
            state,
            (sxml_xpath_lowering_scratch_request){
                .element_count = capacity, .element_size = 1, .element_alignment = 1},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        uint8_t *decimal_text = memory;
        size_t text_count = 0;
        /* With a negative scale, the point goes before the last
           fraction_count digits, after leading zeros when there are
           fewer digits than that. */
        const size_t fraction_count = scale < 0 ? zero_count : 0;
        if (fraction_count >= digit_count && fraction_count > 0) {
            decimal_text[text_count] = '0';
            decimal_text[text_count + 1] = '.';
            text_count += 2;
            for (size_t zero_index = digit_count; zero_index < fraction_count;
                 zero_index += 1) {
                decimal_text[text_count] = '0';
                text_count += 1;
            }
        }
        size_t written_count = 0;
        for (size_t byte_index = 0; byte_index < exponent_index;
             byte_index += 1) {
            const uint8_t byte = text.bytes[byte_index];
            if (byte == '.' || (byte == '0' && written_count == 0)) {
                continue;
            }
            if (fraction_count > 0 && fraction_count < digit_count &&
                written_count == digit_count - fraction_count) {
                decimal_text[text_count] = '.';
                text_count += 1;
            }
            decimal_text[text_count] = byte;
            text_count += 1;
            written_count += 1;
        }
        for (int64_t zero_index = 0; zero_index < scale; zero_index += 1) {
            decimal_text[text_count] = '0';
            text_count += 1;
        }
        sxml_decimal decimal = {0};
        const sxml_decimal_configuration configuration = {
            .allocator = state->allocator,
            /* At least the division digits, which the configuration
               requires even though nothing is divided. */
            .maximum_digit_count =
                capacity < SXML_DECIMAL_DEFAULT_DIVISION_DIGIT_COUNT
                    ? SXML_DECIMAL_DEFAULT_DIVISION_DIGIT_COUNT
                    : (uint32_t)capacity,
            .division_digit_count = SXML_DECIMAL_DEFAULT_DIVISION_DIGIT_COUNT,
        };
        status = sxml_decimal_parse(
            &configuration,
            (sxml_byte_view){.bytes = decimal_text, .byte_count = text_count},
            &decimal);
        sxml_xpath_lowerer_release_scratch(state, memory);
        if (status != SXML_STATUS_OK) {
            /* The front end only gives well-formed literals. */
            return status == SXML_STATUS_MALFORMED_INPUT
                       ? SXML_STATUS_INVALID_ARGUMENT
                       : status;
        }
        double_number = sxml_decimal_to_double(&decimal);
        sxml_decimal_finalize(&decimal);
    }
    return sxml_xpath_lowerer_add_item_constant(
        state, sxml_atomic_item_from_double(double_number), atom);
}

/* ------------------------------------------------------------- Variables */

sxml_status
sxml_xpath_lowerer_push_variable(sxml_xpath_lowerer *state,
                                 sxml_xpath_lowering_scope_entry entry) {
    if (state->scope_entry_count == state->scope_entry_capacity) {
        const size_t new_capacity = state->scope_entry_capacity < 16
                                        ? 16
                                        : state->scope_entry_capacity * 2;
        void *memory = NULL;
        sxml_status status = sxml_xpath_lowerer_allocate_scratch(
            state,
            (sxml_xpath_lowering_scratch_request){
                .element_count = new_capacity,
                .element_size = sizeof(sxml_xpath_lowering_scope_entry),
                .element_alignment = alignof(sxml_xpath_lowering_scope_entry)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (state->scope_entry_count > 0) {
            memcpy(memory, state->scope_entries,
                   state->scope_entry_count * sizeof(sxml_xpath_lowering_scope_entry));
        }
        sxml_xpath_lowerer_release_scratch(state, state->scope_entries);
        state->scope_entries = memory;
        state->scope_entry_capacity = new_capacity;
    }
    state->scope_entries[state->scope_entry_count] = entry;
    state->scope_entry_count += 1;
    return SXML_STATUS_OK;
}

void sxml_xpath_lowerer_pop_variables(sxml_xpath_lowerer *lowerer,
                                      size_t entry_count) {
    if (entry_count < lowerer->scope_entry_count) {
        lowerer->scope_entry_count = entry_count;
    }
}

/* The expanded name of a variable name node (no default namespace). */
sxml_status sxml_xpath_lowerer_resolve_variable_name(sxml_xpath_lowerer *state,
                                         sxml_ast_node_index name_node,
                                         sxml_name_identifier *name) {
    sxml_xpath_resolved_name resolved = {0};
    sxml_status status = sxml_xpath_resolve_name(
        &(sxml_xpath_name_request){
            .ast = state->ast,
            .name_node = name_node,
            .name_role = SXML_XPATH_NAME_ROLE_NO_NAMESPACE,
            .static_context = state->static_context,
            .error_record = state->error_record},
        &resolved);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_name_pool_intern_name(
        state->name_pool,
        &(sxml_name_request){.namespace_uri = resolved.namespace_uri,
                             .local_name = resolved.local_name},
        name);
}

/* Where a variable is, seen from the current function. */
typedef struct variable_lookup {
    bool is_found;
    sxml_ir_atom atom;
} variable_lookup;

static sxml_status look_up_variable(const sxml_xpath_lowerer *state,
                                    sxml_name_identifier name,
                                    variable_lookup *lookup) {
    const sxml_xpath_lowering_function *function = state->function;
    bool is_outer = false;
    sxml_ir_atom atom = {0};
    bool is_found = false;
    for (size_t entry_number = state->scope_entry_count; entry_number > 0;
         entry_number -= 1) {
        const sxml_xpath_lowering_scope_entry *entry =
            &state->scope_entries[entry_number - 1];
        if (entry->variable_name.index == name.index) {
            is_found = true;
            is_outer = entry->function_level != function->function_level;
            atom = entry->atom;
            break;
        }
    }
    if (!is_found) {
        const sxml_variable_declaration_view declarations =
            state->static_context->variable_declarations;
        for (size_t declaration_index = 0;
             declaration_index < declarations.variable_declaration_count;
             declaration_index += 1) {
            if (declarations.variable_declarations[declaration_index]
                    .variable_name.index == name.index) {
                is_found = true;
                is_outer = function->function_level != 0;
                atom = (sxml_ir_atom){
                    .atom_kind = SXML_IR_ATOM_KIND_GLOBAL_VARIABLE,
                    .global_variable = {.value = sxml_xpath_global_number(
                                            state->static_context, declaration_index)}};
                break;
            }
        }
    }
    if (is_found && is_outer) {
        /* A variable of an enclosing function or a global read inside a
           function: its captured slot. */
        is_found = false;
        for (size_t capture_index = 0; capture_index < function->capture_count;
             capture_index += 1) {
            if (function->captures[capture_index].variable_name.index ==
                name.index) {
                atom = function->captures[capture_index].atom;
                is_found = true;
                break;
            }
        }
        if (!is_found) {
            /* The free variable analysis missed it: an error in sxml. */
            return SXML_STATUS_INVALID_ARGUMENT;
        }
    }
    *lookup = (variable_lookup){.is_found = is_found, .atom = atom};
    return SXML_STATUS_OK;
}

static sxml_status lower_variable_reference(sxml_xpath_lowerer *state,
                                            sxml_ast_node_index node,
                                            sxml_ir_atom *atom) {
    sxml_name_identifier name = {0};
    sxml_status status = sxml_xpath_lowerer_resolve_variable_name(
        state, child_of(state, node, SXML_AST_FIELD_NAME), &name);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    variable_lookup lookup = {0};
    status = look_up_variable(state, name, &lookup);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!lookup.is_found) {
        /* XPath 4.0, section 4.3.3: the variable must be in scope. */
        return sxml_xpath_lowerer_report_static_error(
            state, node,
            SXML_BYTE_VIEW_FROM_LITERAL(
                "XPST0008 the variable is not declared"));
    }
    *atom = lookup.atom;
    return SXML_STATUS_OK;
}

/* A context variable (SXML_PARAMETER_DEFAULT_CONTEXT_VARIABLE, D153):
   Q{XSLT}parameter_name when a variable of that name is in scope in the
   current function or captured by it; else, in a template function, the
   entry of that name in the context variables it received (D262); else
   (), bound in block. */
typedef struct context_variable_read {
    sxml_byte_view parameter_name;
    sxml_xpath_lowering_block *block;
    sxml_ast_node_index node;
    bool leaves_missing_unbound;
} context_variable_read;

void sxml_xpath_lowerer_find_context_variable(const sxml_xpath_lowerer *lowerer,
                                              sxml_name_identifier name,
                                              sxml_xpath_context_variable_lookup *lookup) {
    *lookup = (sxml_xpath_context_variable_lookup){
        .is_in_scope = false,
        .atom = {.atom_kind = SXML_IR_ATOM_KIND_NONE},
        .received = {.atom_kind = SXML_IR_ATOM_KIND_NONE}};
    const sxml_xpath_lowering_function *function = lowerer->function;
    if (function == NULL) {
        return;
    }
    sxml_name_identifier received_name = {0};
    if (!sxml_name_pool_find_name(
            lowerer->name_pool,
            &(sxml_name_request){
                .namespace_uri = sxml_well_known_namespace_identifier(SXML_NAMESPACE_XSLT),
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL(SXML_XPATH_CONTEXT_VARIABLES_LOCAL_NAME)},
            &received_name)) {
        received_name.index = 0;
    }
    for (size_t entry_number = lowerer->scope_entry_count; entry_number > 0; entry_number -= 1) {
        const sxml_xpath_lowering_scope_entry *entry = &lowerer->scope_entries[entry_number - 1];
        if (received_name.index != 0 && entry->variable_name.index == received_name.index &&
            entry->function_level == function->function_level) {
            /* What the function received; nothing outside it is in
               scope. The map itself is the context variable of its own
               name (fn:apply-templates passes it on, D262). */
            lookup->received = entry->atom;
            if (name.index == received_name.index &&
                entry->atom.atom_kind != SXML_IR_ATOM_KIND_NONE) {
                lookup->is_in_scope = true;
                lookup->atom = entry->atom;
            }
            return;
        }
        if (entry->variable_name.index != name.index) {
            continue;
        }
        if (entry->function_level == function->function_level) {
            lookup->is_in_scope = true;
            lookup->atom = entry->atom;
            return;
        }
        /* An enclosing function's: only a captured one reaches here. */
        for (size_t capture_index = 0; capture_index < function->capture_count;
             capture_index += 1) {
            if (function->captures[capture_index].variable_name.index == name.index) {
                lookup->is_in_scope = true;
                lookup->atom = function->captures[capture_index].atom;
                return;
            }
        }
        return;
    }
}

static sxml_status read_context_variable(sxml_xpath_lowerer *state,
                                         context_variable_read request,
                                         sxml_ir_atom *atom) {
    sxml_name_identifier name = {0};
    sxml_status status = sxml_name_pool_intern_name(
        state->name_pool,
        &(sxml_name_request){.namespace_uri = sxml_well_known_namespace_identifier(
                                 SXML_NAMESPACE_XSLT),
                             .local_name = request.parameter_name},
        &name);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_xpath_context_variable_lookup lookup;
    sxml_xpath_lowerer_find_context_variable(state, name, &lookup);
    if (lookup.is_in_scope) {
        *atom = lookup.atom;
        return SXML_STATUS_OK;
    }
    const sxml_ir_atom received = lookup.received;
    if (received.atom_kind != SXML_IR_ATOM_KIND_NONE) {
        /* XSLT 4.0, 17.2.2: the value passes through template calls, so
           a template function reads it from the tunnel parameters it
           received: received?Q{XSLT}N, () when none is passed. */
        sxml_item key = {.representation = 0};
        status = sxml_atomic_item_make(
            state->item_heap,
            &(sxml_atomic_item_request){
                .type = sxml_builtin_type_identifier(SXML_TYPE_XS_QNAME),
                .datum = {.datum_kind = SXML_DATUM_KIND_QNAME,
                          .datum_details = {.qname = {.expanded_name = name,
                                                      .namespace_prefix = {.index = 0}}}}},
            &key);
        sxml_ir_atom key_atom = {0};
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_add_item_constant(state, key, &key_atom);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_ir_expression_index lookup_expression = {0};
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = request.node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_LOOKUP,
                               .lookup = {.value = received, .key = key_atom}}},
            &lookup_expression);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = request.block,
                                                      .expression = lookup_expression},
            atom);
    }
    if (request.leaves_missing_unbound) {
        *atom = (sxml_ir_atom){.atom_kind = SXML_IR_ATOM_KIND_NONE};
        return SXML_STATUS_OK;
    }
    sxml_ir_expression_index empty = {0};
    status = sxml_xpath_lowerer_add_empty_sequence(state, request.node, &empty);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_bind_expression(
        state,
        (sxml_xpath_lowering_expression_in_block){.block = request.block,
                                                  .expression = empty},
        atom);
}

/* ----------------------------------------------------------------- Focus */

sxml_status
sxml_xpath_lowerer_add_raise(sxml_xpath_lowerer *state,
                             sxml_xpath_lowering_raise_request request,
                             sxml_ir_expression_index *expression) {
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = request.node,
            .expression = {
                .expression_kind = SXML_IR_EXPRESSION_KIND_RAISE,
                .raise = {.error_status = request.error_status,
                          .error_code = {.namespace_uri = SXML_BYTE_VIEW_FROM_LITERAL(
                                             SXML_ERROR_NAMESPACE_URI),
                                         .local_name = request.code_local_name,
                                         .namespace_prefix =
                                             SXML_BYTE_VIEW_FROM_LITERAL("err")},
                          .description = request.description}}},
        expression);
}

static sxml_status add_absent_focus_raise(sxml_xpath_lowerer *state,
                                          sxml_ast_node_index node,
                                          sxml_ir_expression_index *expression) {
    /* XPath 4.0, section 4.5.6: the body of an inline function has no
       focus; reading it raises XPDY0002 when evaluated. */
    return sxml_xpath_lowerer_add_raise(
        state,
        (sxml_xpath_lowering_raise_request){
            .node = node,
            .error_status = SXML_STATUS_DYNAMIC_ERROR,
            .code_local_name = SXML_BYTE_VIEW_FROM_LITERAL("XPDY0002"),
            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                "the focus is absent in a function body")},
        expression);
}

/* The atom of one part of the current focus, made on first read. */
sxml_status
sxml_xpath_lowerer_read_focus(sxml_xpath_lowerer *state,
                              sxml_xpath_lowering_focus_read request,
                              sxml_ir_atom *atom) {
    sxml_xpath_lowering_focus *focus = state->function->focus;
    const bool is_current_item = request.part == SXML_XPATH_LOWERING_FOCUS_PART_CURRENT_ITEM;
    if (request.part == SXML_XPATH_LOWERING_FOCUS_PART_CURRENT_ITEM) {
        /* XSLT 4.0, 20.3.1: the context item when the outermost
           expression's evaluation started, the focus the embedding gave. */
        request.part = SXML_XPATH_LOWERING_FOCUS_PART_VALUE;
        if (state->embedding_focus != NULL) {
            if (state->embedding_function != state->function) {
                return sxml_xpath_lowerer_report_unsupported(
                    state, request.node,
                    SXML_BYTE_VIEW_FROM_LITERAL(
                        "the current item inside an inline function"));
            }
            focus = state->embedding_focus;
        }
    }
    switch (focus->kind) {
    case SXML_XPATH_LOWERING_FOCUS_KIND_ABSENT: {
        sxml_ir_expression_index raise = {0};
        /* XSLT 4.0, 20.3.1: fn:current() where the current item is
           absent is XTDE1360. */
        sxml_status status =
            is_current_item
                ? sxml_xpath_lowerer_add_raise(
                      state, (sxml_xpath_lowering_raise_request){
                                 .node = request.node,
                                 .error_status = SXML_STATUS_DYNAMIC_ERROR,
                                 .code_local_name = SXML_BYTE_VIEW_FROM_LITERAL("XTDE1360"),
                                 .description = SXML_BYTE_VIEW_FROM_LITERAL(
                                     "fn:current() is evaluated where the current item is "
                                     "absent (XSLT 4.0, 20.3.1)")},
                      &raise)
                : add_absent_focus_raise(state, request.node, &raise);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return bind_in_block(
            state,
            (binding_request){.block = request.block, .expression = raise},
            atom);
    }
    case SXML_XPATH_LOWERING_FOCUS_KIND_FIXED:
        if (request.part == SXML_XPATH_LOWERING_FOCUS_PART_VALUE) {
            *atom = focus->fixed_value;
            return SXML_STATUS_OK;
        }
        return get_shared_constant(state, SXML_LOWERING_SHARED_CONSTANT_ONE, atom);
    case SXML_XPATH_LOWERING_FOCUS_KIND_SLOTS:
        break;
    }
    sxml_ir_slot *slot = request.part == SXML_XPATH_LOWERING_FOCUS_PART_VALUE
                             ? &focus->slots.context_value
                         : request.part == SXML_XPATH_LOWERING_FOCUS_PART_POSITION
                             ? &focus->slots.context_position
                             : &focus->slots.context_size;
    if (slot->value == 0) {
        sxml_status status = sxml_xpath_lowerer_add_slot(state, slot);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if (request.part == SXML_XPATH_LOWERING_FOCUS_PART_VALUE) {
        focus->parts_read.context_value = *slot;
    } else if (request.part == SXML_XPATH_LOWERING_FOCUS_PART_POSITION) {
        focus->parts_read.context_position = *slot;
    } else {
        focus->parts_read.context_size = *slot;
    }
    *atom = sxml_ir_slot_atom(*slot);
    return SXML_STATUS_OK;
}

/* A default function's call (XQuery 4.0, 5.18.3: a default "takes only
   the focus from" the caller's dynamic context, XPath 4.0, 4.5.1.2). */
sxml_status sxml_xpath_lowerer_call_default_function(
    sxml_xpath_lowerer *state, sxml_xpath_lowering_default_call request,
    sxml_ir_atom *atom) {
    const sxml_ir_function *function = sxml_ir_unit_get_function(
        state->unit, (sxml_ir_function_index){.value = request.default_function_number});
    const sxml_ir_slot parts_read[3] = {function->focus.context_value,
                                        function->focus.context_position,
                                        function->focus.context_size};
    static const sxml_xpath_lowering_focus_part parts[3] = {
        SXML_XPATH_LOWERING_FOCUS_PART_VALUE, SXML_XPATH_LOWERING_FOCUS_PART_POSITION,
        SXML_XPATH_LOWERING_FOCUS_PART_SIZE};
    sxml_ir_atom focus_atoms[3] = {{0}};
    /* A default function not lowered yet (one default calling a function
       whose default comes later) names every part; reading them for it
       does not make the reader read them: prolog lowering adds the
       callee's parts to the caller's when all are known. */
    const bool is_pending = function->body.value == 0;
    const sxml_ir_focus parts_before = state->function->focus->parts_read;
    sxml_status status = SXML_STATUS_OK;
    for (size_t part_index = 0; status == SXML_STATUS_OK && part_index < 3;
         part_index += 1) {
        if (parts_read[part_index].value != 0) {
            status = sxml_xpath_lowerer_read_focus(
                state,
                (sxml_xpath_lowering_focus_read){
                    .block = request.block, .node = request.node, .part = parts[part_index]},
                &focus_atoms[part_index]);
            continue;
        }
        sxml_ir_expression_index empty = {0};
        status = sxml_xpath_lowerer_add_empty_sequence(state, request.node, &empty);
        if (status == SXML_STATUS_OK) {
            status = bind_in_block(
                state, (binding_request){.block = request.block, .expression = empty},
                &focus_atoms[part_index]);
        }
    }
    if (is_pending) {
        state->function->focus->parts_read = parts_before;
    }
    sxml_ir_atom_list arguments = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_atoms(
            state->unit, (sxml_ir_atom_view){.atoms = focus_atoms, .atom_count = 3},
            &arguments);
    }
    sxml_ir_expression_index call = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = request.node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_STATIC_CALL,
                    .static_call = {
                        .target = {.target_kind = SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION,
                                   .function = {.value = request.default_function_number}},
                        .arguments = arguments}}},
            &call);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return bind_in_block(state, (binding_request){.block = request.block, .expression = call},
                         atom);
}

/* ---------------------------------------------------- Free variables */

/*
 * Which AST nodes have a variable reference in their subtree: one flag per
 * node, found once per lowering with a walk through the AST's links. The
 * free variable analysis of an inline function skips subtrees without
 * one, so nested inline functions without variables cost linear time, not
 * a walk of every enclosing function's whole body each.
 */
static sxml_status find_variable_subtrees(sxml_xpath_lowerer *state) {
    const sxml_ast *ast = state->ast;
    void *memory = NULL;
    sxml_status status = sxml_xpath_lowerer_allocate_scratch(
        state,
        (sxml_xpath_lowering_scratch_request){.element_count = ast->node_count,
                          .element_size = sizeof(bool),
                          .element_alignment = alignof(bool)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    bool *has_reference = memory;
    for (uint32_t node_index = 0; node_index < ast->node_count; node_index += 1) {
        has_reference[node_index] =
            ast->nodes[node_index].kind == SXML_AST_KIND_VARIABLE_REFERENCE;
    }
    /* Postorder: a node is done when the walk leaves it, and passes its
       flag to its parent. */
    sxml_ast_node_index node = ast->root;
    while (node.value != 0) {
        const sxml_ast_node *current = node_of(state, node);
        if (current->first_child.value != 0) {
            node = current->first_child;
            continue;
        }
        for (;;) {
            const sxml_ast_node *done = node_of(state, node);
            if (node.value == ast->root.value) {
                node = (sxml_ast_node_index){.value = 0};
                break;
            }
            if (has_reference[node.value]) {
                has_reference[done->parent.value] = true;
            }
            if (done->next_sibling.value != 0) {
                node = done->next_sibling;
                break;
            }
            node = done->parent;
        }
    }
    state->has_variable_reference = has_reference;
    return SXML_STATUS_OK;
}

/* The next node of a preorder walk of root's subtree, through the AST's
   links, skipping subtrees without a variable reference; 0 after the
   last. */
static sxml_ast_node_index next_in_subtree(const sxml_xpath_lowerer *state,
                                           sxml_ast_node_index root,
                                           sxml_ast_node_index node) {
    const sxml_ast_node *current = node_of(state, node);
    if (current->first_child.value != 0 &&
        state->has_variable_reference[node.value]) {
        return current->first_child;
    }
    while (node.value != root.value) {
        const sxml_ast_node *walked = node_of(state, node);
        if (walked->next_sibling.value != 0) {
            return walked->next_sibling;
        }
        node = walked->parent;
    }
    return (sxml_ast_node_index){.value = 0};
}

/* A variable name to look for among the bindings of one AST node. */
typedef struct declared_name_query {
    sxml_ast_node_index binding;
    sxml_name_identifier name;
} declared_name_query;

typedef struct declared_name {
    bool is_declared;
} declared_name;

/* Whether a VARIABLE_NAME_AND_TYPE or POSITIONAL_VARIABLE node declares
   name. */
static sxml_status variable_declares(sxml_xpath_lowerer *state,
                                     declared_name_query query,
                                     declared_name *result) {
    sxml_name_identifier name = {0};
    sxml_status status = sxml_xpath_lowerer_resolve_variable_name(
        state, child_of(state, query.binding, SXML_AST_FIELD_NAME), &name);
    if (status == SXML_STATUS_OK) {
        result->is_declared = name.index == query.name.index;
    }
    return status;
}

/* Whether a binding node (a for, let or quantifier binding, a variable
   name and type, a positional variable) declares query.name: one of its
   variables, including every variable of a destructuring let and the key
   and value variables of "for key/value". */
static sxml_status binding_declares(sxml_xpath_lowerer *state, declared_name_query query,
                                    declared_name *result) {
    result->is_declared = false;
    const sxml_ast_kind kind = node_of(state, query.binding)->kind;
    if (kind == SXML_AST_KIND_VARIABLE_NAME_AND_TYPE ||
        kind == SXML_AST_KIND_POSITIONAL_VARIABLE) {
        return variable_declares(state, query, result);
    }
    sxml_status status = SXML_STATUS_OK;
    for (sxml_ast_node_index child = node_of(state, query.binding)->first_child;
         status == SXML_STATUS_OK && !result->is_declared && child.value != 0;
         child = node_of(state, child)->next_sibling) {
        const sxml_ast_kind child_kind = node_of(state, child)->kind;
        sxml_ast_node_index variable = {.value = 0};
        if (child_kind == SXML_AST_KIND_VARIABLE_NAME_AND_TYPE ||
            child_kind == SXML_AST_KIND_POSITIONAL_VARIABLE) {
            variable = child;
        } else if (child_kind == SXML_AST_KIND_FOR_ENTRY_KEY_BINDING ||
                   child_kind == SXML_AST_KIND_FOR_ENTRY_VALUE_BINDING) {
            variable = child_of(state, child, SXML_AST_FIELD_VARIABLE);
        }
        if (variable.value != 0) {
            status = variable_declares(
                state,
                (declared_name_query){.binding = variable, .name = query.name},
                result);
        }
    }
    return status;
}

/* Whether a sibling binding before limit (all of them when limit is 0),
   with the given field, declares name. */
typedef struct earlier_binding_query {
    sxml_ast_node_index parent;
    sxml_ast_field field;
    sxml_ast_node_index limit;
    sxml_name_identifier name;
} earlier_binding_query;

static sxml_status earlier_binding_declares(sxml_xpath_lowerer *state,
                                            earlier_binding_query query,
                                            declared_name *result) {
    for (sxml_ast_node_index binding = child_of(state, query.parent, query.field);
         binding.value != 0 && binding.value != query.limit.value;
         binding = next_of(state, binding)) {
        sxml_status status = binding_declares(
            state, (declared_name_query){.binding = binding, .name = query.name},
            result);
        if (status != SXML_STATUS_OK || result->is_declared) {
            return status;
        }
    }
    result->is_declared = false;
    return SXML_STATUS_OK;
}

/* Whether the variable reference at node, named name, is bound by a
   construct between it and the inline function function_node (XPath 4.0,
   sections 4.13, 4.15 and 4.5.6 give the scopes). */
typedef struct bound_query {
    sxml_ast_node_index reference;
    sxml_ast_node_index function_node;
    sxml_name_identifier name;
} bound_query;

static sxml_status is_bound_inside(sxml_xpath_lowerer *state, bound_query query,
                                   declared_name *result) {
    sxml_ast_node_index child = query.reference;
    sxml_ast_node_index ancestor = node_of(state, child)->parent;
    declared_name found = {.is_declared = false};
    sxml_status status = SXML_STATUS_OK;
    while (status == SXML_STATUS_OK && !found.is_declared &&
           ancestor.value != 0) {
        const sxml_ast_node *ancestor_node = node_of(state, ancestor);
        const sxml_ast_field child_field = node_of(state, child)->field;
        switch ((uint32_t)ancestor_node->kind) {
        case SXML_AST_KIND_INLINE_FUNCTION_EXPRESSION:
            if (child_field == SXML_AST_FIELD_BODY) {
                status = earlier_binding_declares(
                    state,
                    (earlier_binding_query){.parent = ancestor,
                                            .field = SXML_AST_FIELD_PARAMETER,
                                            .limit = {.value = 0},
                                            .name = query.name},
                    &found);
            }
            break;
        case SXML_AST_KIND_FOR_CLAUSE:
        case SXML_AST_KIND_LET_CLAUSE:
            /* Earlier bindings of the same clause are in scope. */
            status = earlier_binding_declares(
                state,
                (earlier_binding_query){.parent = ancestor,
                                        .field = SXML_AST_FIELD_BINDING,
                                        .limit = child,
                                        .name = query.name},
                &found);
            break;
        case SXML_AST_KIND_FLWOR_EXPRESSION:
            /* Every binding of every earlier clause, or of all clauses
               from the return clause. */
            for (sxml_ast_node_index clause =
                     child_of(state, ancestor, SXML_AST_FIELD_CLAUSE);
                 status == SXML_STATUS_OK && !found.is_declared &&
                 clause.value != 0 && clause.value != child.value;
                 clause = next_of(state, clause)) {
                status = earlier_binding_declares(
                    state,
                    (earlier_binding_query){.parent = clause,
                                            .field = SXML_AST_FIELD_BINDING,
                                            .limit = {.value = 0},
                                            .name = query.name},
                    &found);
            }
            break;
        case SXML_AST_KIND_QUANTIFIED_EXPRESSION:
            status = earlier_binding_declares(
                state,
                (earlier_binding_query){
                    .parent = ancestor,
                    .field = SXML_AST_FIELD_BINDING,
                    .limit = child_field == SXML_AST_FIELD_BINDING
                                 ? child
                                 : (sxml_ast_node_index){.value = 0},
                    .name = query.name},
                &found);
            break;
        default:
            break;
        }
        if (ancestor.value == query.function_node.value) {
            break;
        }
        child = ancestor;
        ancestor = ancestor_node->parent;
    }
    result->is_declared = found.is_declared;
    return status;
}

/* The free variables of an inline function and what they are in the
   enclosing function's frame. */
typedef struct free_variables {
    /* Every free variable, capture_count of them. */
    sxml_xpath_lowering_capture_entry *captures;
    size_t capture_count;
    size_t capture_capacity;
    /* The atoms the captured ones (not constants) have in the enclosing
       frame, captured_count of them. */
    sxml_ir_atom *outer_atoms;
    size_t captured_count;
} free_variables;

static sxml_status add_free_variable(sxml_xpath_lowerer *state, free_variables *variables,
                                     sxml_xpath_lowering_capture_entry capture) {
    if (variables->capture_count == variables->capture_capacity) {
        const size_t new_capacity =
            variables->capture_capacity < 4 ? 4
                                            : variables->capture_capacity * 2;
        void *capture_memory = NULL;
        void *atom_memory = NULL;
        sxml_status status = sxml_xpath_lowerer_allocate_scratch(
            state,
            (sxml_xpath_lowering_scratch_request){
                .element_count = new_capacity,
                .element_size = sizeof(sxml_xpath_lowering_capture_entry),
                .element_alignment =
                    alignof(sxml_xpath_lowering_capture_entry)},
            &capture_memory);
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_allocate_scratch(
                state,
                (sxml_xpath_lowering_scratch_request){.element_count = new_capacity,
                                  .element_size = sizeof(sxml_ir_atom),
                                  .element_alignment = alignof(sxml_ir_atom)},
                &atom_memory);
        }
        if (status != SXML_STATUS_OK) {
            sxml_xpath_lowerer_release_scratch(state, capture_memory);
            return status;
        }
        if (variables->capture_count > 0) {
            memcpy(capture_memory, variables->captures,
                   variables->capture_count * sizeof(sxml_xpath_lowering_capture_entry));
            memcpy(atom_memory, variables->outer_atoms,
                   variables->capture_count * sizeof(sxml_ir_atom));
        }
        sxml_xpath_lowerer_release_scratch(state, variables->captures);
        sxml_xpath_lowerer_release_scratch(state, variables->outer_atoms);
        variables->captures = capture_memory;
        variables->outer_atoms = atom_memory;
        variables->capture_capacity = new_capacity;
    }
    variables->captures[variables->capture_count] = capture;
    variables->capture_count += 1;
    return SXML_STATUS_OK;
}

/* Finds the free variables of the inline function at function_node; slots
   are numbered from first_slot. */
typedef struct free_variable_request {
    sxml_ast_node_index function_node;
    uint32_t first_slot;
} free_variable_request;

static sxml_status find_free_variables(sxml_xpath_lowerer *state,
                                       free_variable_request request,
                                       free_variables *variables) {
    const sxml_ast_node_index body =
        child_of(state, request.function_node, SXML_AST_FIELD_BODY);
    sxml_status status = SXML_STATUS_OK;
    if (state->has_variable_reference == NULL) {
        status = find_variable_subtrees(state);
    }
    for (sxml_ast_node_index walked_node = body;
         status == SXML_STATUS_OK && walked_node.value != 0;
         walked_node = next_in_subtree(state, body, walked_node)) {
        const sxml_ast_node_index node = walked_node;
        if (node_of(state, node)->kind != SXML_AST_KIND_VARIABLE_REFERENCE) {
            continue;
        }
        sxml_name_identifier name = {0};
        status = sxml_xpath_lowerer_resolve_variable_name(
            state, child_of(state, node, SXML_AST_FIELD_NAME), &name);
        if (status != SXML_STATUS_OK) {
            break;
        }
        bool is_known = false;
        for (size_t capture_index = 0;
             capture_index < variables->capture_count; capture_index += 1) {
            if (variables->captures[capture_index].variable_name.index ==
                name.index) {
                is_known = true;
                break;
            }
        }
        if (is_known) {
            continue;
        }
        declared_name bound = {.is_declared = false};
        status = is_bound_inside(
            state,
            (bound_query){.reference = node,
                          .function_node = request.function_node,
                          .name = name},
            &bound);
        if (status != SXML_STATUS_OK || bound.is_declared) {
            continue;
        }
        variable_lookup lookup = {0};
        status = look_up_variable(state, name, &lookup);
        if (status != SXML_STATUS_OK || !lookup.is_found) {
            /* Not declared anywhere: lowering the reference reports
               XPST0008 at it. */
            continue;
        }
        /* A constant needs no capture: the function reads it directly.
           Nor does an XQuery or XSLT global: the function's unit reads its
           own global table at call time (D154), so a variable whose value
           is a closure that reads the variable itself is no cycle (XQuery
           4.0, 5.16; D135 (c); XSLT 4.0, 9.7: a global variable is in
           scope in its own declaration, D275). XPath's globals, the
           host's external variables, are captured, so its function items
           read them after the evaluation too (D55). */
        const bool is_constant =
            lookup.atom.atom_kind == SXML_IR_ATOM_KIND_CONSTANT ||
            (lookup.atom.atom_kind == SXML_IR_ATOM_KIND_GLOBAL_VARIABLE &&
             (state->language == SXML_LANGUAGE_XQUERY ||
              state->language == SXML_LANGUAGE_XSLT));
        status = add_free_variable(
            state, variables,
            (sxml_xpath_lowering_capture_entry){
                .variable_name = name,
                .atom = is_constant
                            ? lookup.atom
                            : sxml_ir_slot_atom((sxml_ir_slot){
                                  .value = request.first_slot +
                                           (uint32_t)variables->captured_count})});
        if (status == SXML_STATUS_OK && !is_constant) {
            variables->outer_atoms[variables->captured_count] = lookup.atom;
            variables->captured_count += 1;
        }
    }
    return status;
}

/* ------------------------------------------------------------- Lowering */

sxml_status sxml_xpath_lowerer_bind_expression(
    sxml_xpath_lowerer *state, sxml_xpath_lowering_expression_in_block request,
    sxml_ir_atom *atom) {
    return bind_in_block(state,
                         (binding_request){.block = request.block,
                                           .expression = request.expression},
                         atom);
}

/* Lowers a body with a new focus of kind SLOTS, and writes the slots it
   bound to *focus_slots. */
typedef struct focused_body {
    sxml_ast_node_index node;
    /* Slots already chosen (the value slot of a for clause); others are
       made on first read. */
    sxml_ir_focus preset_slots;
} focused_body;

/* ----------------------------------------------------------- Literals */

static bool is_atom_kind(sxml_ast_kind kind) {
    switch ((uint32_t)kind) {
    case SXML_AST_KIND_INTEGER_LITERAL:
    case SXML_AST_KIND_HEX_INTEGER_LITERAL:
    case SXML_AST_KIND_BINARY_INTEGER_LITERAL:
    case SXML_AST_KIND_DECIMAL_LITERAL:
    case SXML_AST_KIND_DOUBLE_LITERAL:
    case SXML_AST_KIND_STRING_LITERAL:
    case SXML_AST_KIND_QNAME_LITERAL:
    case SXML_AST_KIND_VARIABLE_REFERENCE:
        return true;
    default:
        return false;
    }
}

static sxml_status lower_qname_literal(sxml_xpath_lowerer *state,
                                       sxml_ast_node_index node,
                                       sxml_ir_atom *atom) {
    const sxml_ast_node_index name_node =
        child_of(state, node, SXML_AST_FIELD_NAME);
    /* XPath 4.0, section 4.3.1.3: an unprefixed QName literal is in no
       namespace. */
    sxml_xpath_resolved_name resolved = {0};
    sxml_status status = sxml_xpath_resolve_name(
        &(sxml_xpath_name_request){
            .ast = state->ast,
            .name_node = name_node,
            .name_role = SXML_XPATH_NAME_ROLE_NO_NAMESPACE,
            .static_context = state->static_context,
            .error_record = state->error_record},
        &resolved);
    sxml_name_identifier name = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_intern_name(
            state->name_pool,
            &(sxml_name_request){.namespace_uri = resolved.namespace_uri,
                                 .local_name = resolved.local_name},
            &name);
    }
    sxml_namespace_prefix_identifier prefix = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_intern_namespace_prefix(
            state->name_pool,
            sxml_ast_get_text(state->ast,
                              node_of(state, name_node)->payload.name.namespace_prefix),
            &prefix);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return add_atomic_constant(
        state,
        (atomic_constant){
            .type = sxml_builtin_type_identifier(SXML_TYPE_XS_QNAME),
            .datum = {.datum_kind = SXML_DATUM_KIND_QNAME,
                      .datum_details = {.qname = {.expanded_name = name,
                                                  .namespace_prefix = prefix}}}},
        atom);
}


/*
 * A cast of a string constant to xs:QName, resolved while lowering: the
 * prefix through the statically known namespaces of the expression
 * (XPath 4.0, 19.3.5; F&O 4.0, 22.1.2.4), which at run time only the
 * unit's or the module's are (D84), not those of an XSLT element inside
 * a template. *is_folded false (and nothing made) for anything else: a
 * value that is no string constant, no prefixed lexical QName, or a
 * prefix the static context does not bind (left to run time, which
 * raises its error).
 */
/* Whether a cast to type resolves namespace prefixes: an atomic type
   derived from xs:QName or xs:NOTATION, or a union, choice or list that
   may have one among its members (taken to, without looking deeper). */
static bool is_namespace_sensitive(const sxml_xpath_lowerer *state, sxml_type_identifier type) {
    sxml_type_description description;
    if (sxml_type_registry_describe_type(state->type_registry, type, &description) !=
        SXML_STATUS_OK) {
        return false;
    }
    if (description.variety == SXML_TYPE_VARIETY_UNION ||
        description.variety == SXML_TYPE_VARIETY_CHOICE ||
        description.variety == SXML_TYPE_VARIETY_LIST) {
        return true;
    }
    return description.variety == SXML_TYPE_VARIETY_ATOMIC &&
           (sxml_type_registry_is_derived_from(
                state->type_registry,
                (sxml_type_pair){.derived_type = type,
                                 .base_type = sxml_builtin_type_identifier(SXML_TYPE_XS_QNAME)}) ||
            sxml_type_registry_is_derived_from(
                state->type_registry,
                (sxml_type_pair){.derived_type = type,
                                 .base_type =
                                     sxml_builtin_type_identifier(SXML_TYPE_XS_NOTATION)}));
}

/* A cast to a namespace-sensitive type records the statically known
   namespaces of its place: in XQuery those of the module, extended by
   the declarations of enclosing direct constructors (XQuery 4.0,
   4.12.1.2), in XSLT those of the stylesheet element the expression is
   on (XSLT 4.0, 5.1.1); F&O 4.0, 23.2; D84, D263. XPath uses the unit's
   (an empty list). */
static sxml_status add_place_namespaces(sxml_xpath_lowerer *state,
                                        sxml_ir_namespace_binding_list *list) {
    *list = (sxml_ir_namespace_binding_list){.first_namespace_binding_index = 0,
                                             .namespace_binding_count = 0};
    const sxml_namespace_binding_view bindings = state->static_context->namespace_bindings;
    if (state->language == SXML_LANGUAGE_XPATH || bindings.namespace_binding_count == 0) {
        return SXML_STATUS_OK;
    }
    return sxml_ir_unit_add_namespace_bindings(state->unit, bindings, list);
}

static sxml_status add_cast_namespaces(sxml_xpath_lowerer *state, sxml_ir_cast *cast) {
    if (!is_namespace_sensitive(state, cast->target_type)) {
        cast->namespace_bindings = (sxml_ir_namespace_binding_list){
            .first_namespace_binding_index = 0, .namespace_binding_count = 0};
        return SXML_STATUS_OK;
    }
    return add_place_namespaces(state, &cast->namespace_bindings);
}

typedef struct qname_folding {
    bool is_folded;
    sxml_ir_atom constant;
} qname_folding;

static sxml_status fold_qname_cast(sxml_xpath_lowerer *state, const sxml_ir_cast *cast,
                                   qname_folding *folding) {
    folding->is_folded = false;
    /* XQuery's direct constructors bind prefixes the static context does
       not show, so its casts stay as they are. */
    if (state->language == SXML_LANGUAGE_XQUERY ||
        cast->target_type.index != (uint32_t)SXML_TYPE_XS_QNAME ||
        cast->value.atom_kind != SXML_IR_ATOM_KIND_CONSTANT) {
        return SXML_STATUS_OK;
    }
    sxml_item item = {0};
    sxml_atomic_datum datum;
    if (sxml_sequence_get_item(sxml_ir_unit_get_constant(state->unit, cast->value.constant),
                               (sxml_item_request){.item_index = 0, .error_record = NULL},
                               &item) != SXML_STATUS_OK ||
        sxml_item_get_kind(item) != SXML_ITEM_KIND_ATOMIC ||
        sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK ||
        datum.datum_kind != SXML_DATUM_KIND_STRING) {
        return SXML_STATUS_OK;
    }
    const sxml_byte_view lexical = sxml_xml_text_trim_whitespace(datum.datum_details.string.utf8);
    const uint8_t *colon =
        lexical.byte_count > 0 ? memchr(lexical.bytes, ':', lexical.byte_count) : NULL;
    if (colon == NULL) {
        return SXML_STATUS_OK;
    }
    const sxml_byte_view prefix = {.bytes = lexical.bytes,
                                   .byte_count = (size_t)(colon - lexical.bytes)};
    const sxml_byte_view local = {.bytes = colon + 1,
                                  .byte_count = lexical.byte_count - prefix.byte_count - 1U};
    if (!sxml_xml_text_is_ncname(prefix) || !sxml_xml_text_is_ncname(local)) {
        return SXML_STATUS_OK;
    }
    sxml_namespace_prefix_identifier prefix_identifier = {0};
    sxml_status status =
        sxml_name_pool_intern_namespace_prefix(state->name_pool, prefix, &prefix_identifier);
    const sxml_namespace_binding_view bindings = state->static_context->namespace_bindings;
    sxml_namespace_uri_identifier uri = {0};
    for (size_t binding_index = 0;
         status == SXML_STATUS_OK && binding_index < bindings.namespace_binding_count;
         binding_index += 1) {
        if (bindings.namespace_bindings[binding_index].namespace_prefix.index ==
            prefix_identifier.index) {
            uri = bindings.namespace_bindings[binding_index].namespace_uri;
        }
    }
    if (status != SXML_STATUS_OK || uri.index == 0) {
        return status;
    }
    sxml_name_identifier name = {0};
    status = sxml_name_pool_intern_name(
        state->name_pool, &(sxml_name_request){.namespace_uri = uri, .local_name = local}, &name);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    folding->is_folded = true;
    return add_atomic_constant(
        state,
        (atomic_constant){.type = sxml_builtin_type_identifier(SXML_TYPE_XS_QNAME),
                          .datum = {.datum_kind = SXML_DATUM_KIND_QNAME,
                                    .datum_details = {.qname = {.expanded_name = name,
                                                                .namespace_prefix =
                                                                    prefix_identifier}}}},
        &folding->constant);
}

/* The atom of a literal or variable reference. */
static sxml_status lower_atom_node(sxml_xpath_lowerer *state, sxml_ast_node_index node,
                                   sxml_ir_atom *atom) {
    switch ((uint32_t)node_of(state, node)->kind) {
    case SXML_AST_KIND_INTEGER_LITERAL:
        return add_integer_constant(
            state,
            (integer_digits){.digits = text_of(state, node), .base = 10},
            atom);
    case SXML_AST_KIND_HEX_INTEGER_LITERAL:
        return add_integer_constant(
            state,
            (integer_digits){.digits = text_of(state, node), .base = 16},
            atom);
    case SXML_AST_KIND_BINARY_INTEGER_LITERAL:
        return add_integer_constant(
            state, (integer_digits){.digits = text_of(state, node), .base = 2},
            atom);
    case SXML_AST_KIND_DECIMAL_LITERAL:
        /* XPath 4.0, A.3.1, DecimalLiteral: an xs:decimal; its text is an
           xs:decimal lexical form. */
        return add_atomic_constant(
            state,
            (atomic_constant){
                .type = sxml_builtin_type_identifier(SXML_TYPE_XS_DECIMAL),
                .datum = {.datum_kind = SXML_DATUM_KIND_DECIMAL,
                          .datum_details = {.decimal_text =
                                                text_of(state, node)}}},
            atom);
    case SXML_AST_KIND_DOUBLE_LITERAL:
        return add_double_constant(state, text_of(state, node), atom);
    case SXML_AST_KIND_STRING_LITERAL:
        return sxml_xpath_lowerer_add_string_constant(state, text_of(state, node), atom);
    case SXML_AST_KIND_QNAME_LITERAL:
        return lower_qname_literal(state, node, atom);
    case SXML_AST_KIND_VARIABLE_REFERENCE:
        return lower_variable_reference(state, node, atom);
    default:
        return SXML_STATUS_INVALID_ARGUMENT;
    }
}

/* ------------------------------------------------------ Annotations */

/* The item of one annotation value (5.15: a literal, a negated numeric
   literal, a QName literal, true() or false()), borrowed from the unit's
   constants. */
static sxml_status annotation_value(sxml_xpath_lowerer *state, sxml_ast_node_index node,
                                    sxml_item *item) {
    const sxml_ast_kind kind = node_of(state, node)->kind;
    sxml_ir_atom atom = {0};
    sxml_status status = SXML_STATUS_OK;
    if (kind == SXML_AST_KIND_BOOLEAN_CONSTANT) {
        status = get_shared_constant(state,
                                     (node_of(state, node)->flags & SXML_AST_FLAG_TRUE) != 0
                                         ? SXML_LOWERING_SHARED_CONSTANT_TRUE
                                         : SXML_LOWERING_SHARED_CONSTANT_FALSE,
                                     &atom);
    } else if (kind == SXML_AST_KIND_NEGATIVE_NUMERIC_LITERAL) {
        status = lower_atom_node(state, child_of(state, node, SXML_AST_FIELD_VALUE), &atom);
        sxml_sequence negated = sxml_sequence_empty();
        if (status == SXML_STATUS_OK) {
            status = sxml_operator_make_unary_minus_value(
                state->static_context->item_heap,
                &(sxml_unary_arithmetic_request){
                    .operand = sxml_ir_unit_get_constant(state->unit, atom.constant),
                    .error_record = state->error_record},
                &negated);
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_constant_index constant = {0};
            status = sxml_ir_unit_add_constant(state->unit, negated, &constant);
            atom = constant_atom(constant);
        }
        sxml_sequence_release(negated);
    } else if (is_atom_kind(kind) && kind != SXML_AST_KIND_VARIABLE_REFERENCE) {
        status = lower_atom_node(state, node, &atom);
    } else {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_sequence_get_item(sxml_ir_unit_get_constant(state->unit, atom.constant),
                                  (sxml_item_request){.item_index = 0, .error_record = NULL},
                                  item);
}

/* The expanded name of an annotation (the annotation namespace rule:
   unprefixed names are in http://www.w3.org/2012/xquery), by its NAME
   child; a COMPATIBILITY_ANNOTATION has none (name_node 0). */
static sxml_status annotation_name(sxml_xpath_lowerer *state, sxml_ast_node_index name_node,
                                   sxml_name_identifier *name) {
    sxml_xpath_resolved_name resolved = {0};
    if (name_node.value == 0) {
        /* "declare updating function" is %updating (XQuery Update
           Facility 3.0, 5.4; D187). */
        sxml_namespace_uri_identifier xquery_namespace = {0};
        const sxml_status status = sxml_name_pool_intern_namespace_uri(
            state->name_pool, SXML_BYTE_VIEW_FROM_LITERAL("http://www.w3.org/2012/xquery"),
            &xquery_namespace);
        return status != SXML_STATUS_OK
                   ? status
                   : sxml_name_pool_intern_name(
                         state->name_pool,
                         &(sxml_name_request){.namespace_uri = xquery_namespace,
                                              .local_name =
                                                  SXML_BYTE_VIEW_FROM_LITERAL("updating")},
                         name);
    }
    sxml_status status = sxml_xpath_resolve_name(
        &(sxml_xpath_name_request){.ast = state->ast,
                                   .name_node = name_node,
                                   .name_role = SXML_XPATH_NAME_ROLE_NO_NAMESPACE,
                                   .static_context = state->static_context,
                                   .error_record = state->error_record},
        &resolved);
    if (status == SXML_STATUS_OK && node_of(state, name_node)->kind == SXML_AST_KIND_NCNAME) {
        status = sxml_name_pool_intern_namespace_uri(
            state->name_pool, SXML_BYTE_VIEW_FROM_LITERAL("http://www.w3.org/2012/xquery"),
            &resolved.namespace_uri);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_name_pool_intern_name(
        state->name_pool,
        &(sxml_name_request){.namespace_uri = resolved.namespace_uri,
                             .local_name = resolved.local_name},
        name);
}

sxml_status sxml_xpath_lowerer_read_annotations(sxml_xpath_lowerer *state,
                                                sxml_ast_node_index owner,
                                                sxml_function_annotation_view *annotations) {
    *annotations = (sxml_function_annotation_view){.function_annotations = NULL,
                                                   .function_annotation_count = 0};
    size_t annotation_count = 0;
    size_t value_count = 0;
    for (sxml_ast_node_index annotation = child_of(state, owner, SXML_AST_FIELD_ANNOTATION);
         annotation.value != 0; annotation = next_of(state, annotation)) {
        annotation_count += 1;
        for (sxml_ast_node_index value = child_of(state, annotation, SXML_AST_FIELD_VALUE);
             value.value != 0; value = next_of(state, value)) {
            value_count += 1;
        }
    }
    if (annotation_count == 0) {
        return SXML_STATUS_OK;
    }
    sxml_function_annotation *read = NULL;
    sxml_item *values = NULL;
    sxml_status status = sxml_xpath_lowerer_allocate_scratch(
        state,
        (sxml_xpath_lowering_scratch_request){.element_count = annotation_count,
                                              .element_size = sizeof(sxml_function_annotation),
                                              .element_alignment =
                                                  alignof(sxml_function_annotation)},
        (void **)&read);
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_allocate_scratch(
            state,
            (sxml_xpath_lowering_scratch_request){.element_count = value_count,
                                                  .element_size = sizeof(sxml_item),
                                                  .element_alignment = alignof(sxml_item)},
            (void **)&values);
    }
    size_t annotation_index = 0;
    size_t next_value = 0;
    for (sxml_ast_node_index annotation = child_of(state, owner, SXML_AST_FIELD_ANNOTATION);
         status == SXML_STATUS_OK && annotation.value != 0;
         annotation = next_of(state, annotation)) {
        const size_t first_value = next_value;
        sxml_name_identifier name = {0};
        status = annotation_name(state, child_of(state, annotation, SXML_AST_FIELD_NAME), &name);
        for (sxml_ast_node_index value = child_of(state, annotation, SXML_AST_FIELD_VALUE);
             status == SXML_STATUS_OK && value.value != 0; value = next_of(state, value)) {
            status = annotation_value(state, value, &values[next_value]);
            next_value += 1;
        }
        read[annotation_index] = (sxml_function_annotation){
            .annotation_name = name,
            .annotation_values = {.items = &values[first_value],
                                  .item_count = next_value - first_value}};
        annotation_index += 1;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_function_annotations(
            state->unit,
            (sxml_function_annotation_view){.function_annotations = read,
                                            .function_annotation_count = annotation_count},
            annotations);
    }
    sxml_xpath_lowerer_release_scratch(state, values);
    sxml_xpath_lowerer_release_scratch(state, read);
    return status;
}

/* ------------------------------------------------------------ Types */

sxml_status sxml_xpath_lowerer_resolve_sequence_type(sxml_xpath_lowerer *state,
                                         sxml_ast_node_index node,
                                         sxml_sequence_type *sequence_type) {
    return sxml_xpath_resolve_sequence_type(
        &(sxml_xpath_type_request){.ast = state->ast,
                                   .type_node = node,
                                   .static_context = state->static_context,
                                   .error_record = state->error_record},
        sequence_type);
}

sxml_status
sxml_xpath_lowerer_resolve_item_type(sxml_xpath_lowerer *state,
                                     sxml_ast_node_index node,
                                     sxml_type_identifier *item_type) {
    return sxml_xpath_resolve_item_type(
        &(sxml_xpath_type_request){.ast = state->ast,
                                   .type_node = node,
                                   .static_context = state->static_context,
                                   .error_record = state->error_record},
        item_type);
}

/* The sequence type of an optional TYPE_DECLARATION; item()* without. */
static sxml_status resolve_declared_type(sxml_xpath_lowerer *state,
                                         sxml_ast_node_index declaration,
                                         sxml_sequence_type *sequence_type) {
    if (declaration.value == 0) {
        *sequence_type = (sxml_sequence_type){
            .item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
            .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE};
        return SXML_STATUS_OK;
    }
    return sxml_xpath_lowerer_resolve_sequence_type(
        state, child_of(state, declaration, SXML_AST_FIELD_TYPE), sequence_type);
}

static bool accepts_everything(sxml_sequence_type sequence_type) {
    return sequence_type.item_type.index == SXML_TYPE_ITEM &&
           sequence_type.occurrence == SXML_OCCURRENCE_ZERO_OR_MORE;
}

/* True when a constant atom already matches sequence_type, so coercing
   it would change nothing: one atomic item whose type is a subtype of the
   item type (XPath 4.0, section 3.4.2, no conversion applies). */
typedef struct constant_match {
    sxml_ir_atom value;
    sxml_sequence_type sequence_type;
} constant_match;

static bool constant_matches(const sxml_xpath_lowerer *state, constant_match request) {
    if (request.value.atom_kind != SXML_IR_ATOM_KIND_CONSTANT ||
        (request.sequence_type.occurrence & SXML_OCCURRENCE_EXACTLY_ONE) == 0) {
        return false;
    }
    const sxml_sequence value =
        sxml_ir_unit_get_constant(state->unit, request.value.constant);
    uint64_t item_count = 0;
    sxml_item item = {0};
    if (sxml_sequence_count(value, NULL, &item_count) != SXML_STATUS_OK ||
        item_count != 1 ||
        sxml_sequence_get_item(
            value, (sxml_item_request){.item_index = 0, .error_record = NULL},
            &item) != SXML_STATUS_OK ||
        sxml_item_get_kind(item) != SXML_ITEM_KIND_ATOMIC) {
        return false;
    }
    return sxml_type_registry_is_subtype(
        state->type_registry,
        (sxml_type_pair){.derived_type = sxml_item_get_type_annotation(item),
                         .base_type = request.sequence_type.item_type});
}

sxml_status
sxml_xpath_lowerer_coerce_atom(sxml_xpath_lowerer *state,
                               sxml_xpath_lowering_coercion_request request,
                               sxml_ir_atom *atom) {
    if (accepts_everything(request.sequence_type) ||
        constant_matches(state,
                         (constant_match){.value = request.value,
                                          .sequence_type =
                                              request.sequence_type})) {
        *atom = request.value;
        return SXML_STATUS_OK;
    }
    sxml_ir_expression_index coercion = {0};
    sxml_status status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = request.node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_COERCE,
                           .coercion = {.value = request.value,
                                        .sequence_type = request.sequence_type,
                                        .role = request.role}}},
        &coercion);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_bind_expression(
        state,
        (sxml_xpath_lowering_expression_in_block){.block = request.block,
                                                  .expression = coercion},
        atom);
}

sxml_status sxml_xpath_lowerer_register_signature(
    sxml_xpath_lowerer *state, sxml_xpath_lowering_signature_request request,
    sxml_type_identifier *signature) {
    return sxml_type_registry_register_item_type(
        state->type_registry,
        &(sxml_type_description){
            .variety = SXML_TYPE_VARIETY_FUNCTION,
            .variety_details = {.function_type = {.is_any_function = false,
                                                  .parameter_types =
                                                      request.parameter_types,
                                                  .result_type =
                                                      request.result_type}}},
        signature);
}

/* ------------------------------------------------------------ Functions */

void sxml_xpath_lowerer_enter_function(
    sxml_xpath_lowerer *state, sxml_xpath_lowering_function_frame *frame) {
    frame->outer_function = state->function;
    frame->outer_scope_entry_count = state->scope_entry_count;
    frame->function.focus = &frame->focus;
    state->function = &frame->function;
}

void sxml_xpath_lowerer_leave_function(
    sxml_xpath_lowerer *state, sxml_xpath_lowering_function_frame *frame) {
    state->function = frame->outer_function;
    state->scope_entry_count = frame->outer_scope_entry_count;
}

/* A function of the unit made by lowering itself: a partial application,
   a focus-dependent function reference. Its body is one expression over
   its parameters and captures. */
typedef struct closure_request {
    sxml_ast_node_index node;
    /* The name of a named function reference's closure (XPath 4.0,
       section 4.5.4: the function item has the function's name, so
       fn:last#0 and fn:position#0 differ; D143); 0 otherwise. */
    sxml_name_identifier function_name;
    sxml_type_identifier signature;
    uint32_t parameter_count;
    sxml_ir_atom_view captured_atoms;
} closure_request;

/* Adds the closure's function (body still 0) and writes its index. */
static sxml_status add_closure_function(sxml_xpath_lowerer *state,
                                        closure_request request,
                                        sxml_ir_function_index *function) {
    sxml_ir_atom_list captures = {0};
    sxml_status status =
        sxml_ir_unit_add_atoms(state->unit, request.captured_atoms, &captures);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const uint64_t slot_count =
        (uint64_t)request.parameter_count + request.captured_atoms.atom_count;
    if (slot_count >= UINT32_MAX) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    return sxml_ir_unit_add_function(
        state->unit,
        &(sxml_ir_function){
            .function_name = request.function_name,
            .signature = request.signature,
            .parameter_count = request.parameter_count,
            .captured_variables = captures,
            .defining_function = state->function->function_index,
            .slot_count = (uint32_t)slot_count,
            .body = {.value = 0},
            .source_span = span_of(state, request.node),
            /* The module of the code it is written in: its static base
               URI, and the source name of its errors (D169). */
            .module_number = state->static_context->ir_module_number},
        function);
}

typedef struct closure_body {
    sxml_ir_function_index function;
    sxml_ir_expression body;
    sxml_ast_node_index node;
    uint32_t local_slot_count;
} closure_body;

/* Sets a closure's body and writes the FUNCTION_DEFINITION that makes it. */
static sxml_status finish_closure(sxml_xpath_lowerer *state, closure_body request,
                                  sxml_ir_expression_index *definition) {
    sxml_ir_expression_index body = {0};
    sxml_status status = sxml_xpath_lowerer_add_expression(
        state, (sxml_xpath_lowering_expression_to_add){.node = request.node,
                                   .expression = request.body},
        &body);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_ir_function_replacement replacement = {
        .index = request.function,
        .function = *sxml_ir_unit_get_function(state->unit, request.function)};
    replacement.function.body = body;
    replacement.function.slot_count += request.local_slot_count;
    status = sxml_ir_unit_replace_function(state->unit, &replacement);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = request.node,
            .expression = {
                .expression_kind = SXML_IR_EXPRESSION_KIND_FUNCTION_DEFINITION,
                .function_definition = {.function = request.function}}},
        definition);
}

/* --------------------------------------------------- Static calls */

/* One argument of a call being prepared. */
typedef struct call_argument {
    bool is_placeholder;
    sxml_ir_atom atom;
    /* For a placeholder: its place among the call's placeholders as
       written (from 1), the parameter of the partial application it
       becomes (XPath 4.0, 4.5.2.5: "in the order of the placeholders";
       keyword placeholders need not follow parameter order). */
    uint32_t placeholder_number;
} call_argument;

/* A static call or partial application, resolved, with its arguments as
   atoms (placeholders aside), not yet emitted. */
typedef struct prepared_call {
    sxml_ast_node_index node;
    sxml_function_entry entry;
    /* The function's name as the call gives it; 0 when not known. */
    sxml_name_identifier function_name;
    call_argument *arguments;
    size_t argument_count;
    size_t placeholder_count;
} prepared_call;

static sxml_ir_function_target target_of(const sxml_function_entry *entry) {
    switch (entry->entry_kind) {
    case SXML_FUNCTION_ENTRY_KIND_NATIVE:
        return (sxml_ir_function_target){
            .target_kind = SXML_IR_FUNCTION_TARGET_KIND_NATIVE,
            .native_function = entry->native_function};
    case SXML_FUNCTION_ENTRY_KIND_CONSTRUCTOR:
        return (sxml_ir_function_target){
            .target_kind = SXML_IR_FUNCTION_TARGET_KIND_CONSTRUCTOR,
            .constructor_type = entry->constructor_type};
    case SXML_FUNCTION_ENTRY_KIND_IR_FUNCTION:
        return (sxml_ir_function_target){
            .target_kind = SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION,
            .function = {.value = entry->ir_function_number}};
    case SXML_FUNCTION_ENTRY_KIND_FUNCTION_ITEM:
    case SXML_FUNCTION_ENTRY_KIND_NONE:
        break;
    }
    return (sxml_ir_function_target){.target_kind =
                                         SXML_IR_FUNCTION_TARGET_KIND_NONE};
}

/* A call of a function entry with its arguments, as the call's IR. */
typedef struct entry_call {
    const sxml_function_entry *entry;
    sxml_ir_atom_list arguments;
    uint32_t module_number;
} entry_call;

/* A STATIC_CALL of the entry's target, or, for a function item entry, a
   DYNAMIC_CALL of the item as a constant (D196). */
static sxml_status make_entry_call(sxml_xpath_lowerer *state, const entry_call *call,
                                   sxml_ir_expression *expression) {
    if (call->entry->entry_kind == SXML_FUNCTION_ENTRY_KIND_FUNCTION_ITEM) {
        /* The table lends the item; the unit's constant owns one more
           reference. */
        sxml_item_retain(call->entry->function_item);
        sxml_ir_atom function_item = {0};
        const sxml_status status =
            sxml_xpath_lowerer_add_item_constant(state, call->entry->function_item, &function_item);
        *expression = (sxml_ir_expression){
            .expression_kind = SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL,
            .dynamic_call = {.function_item = function_item, .arguments = call->arguments}};
        return status;
    }
    *expression = (sxml_ir_expression){
        .expression_kind = SXML_IR_EXPRESSION_KIND_STATIC_CALL,
        .static_call = {.target = target_of(call->entry),
                        .arguments = call->arguments,
                        .module_number = call->module_number}};
    if (state->language == SXML_LANGUAGE_XQUERY &&
        call->entry->entry_kind == SXML_FUNCTION_ENTRY_KIND_NATIVE &&
        call->entry->native_function != NULL &&
        (call->entry->native_function->properties & SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT) !=
            0) {
        /* The callee may resolve lexical QNames (eqname-007). */
        return add_place_namespaces(state, &expression->static_call.namespace_bindings);
    }
    return SXML_STATUS_OK;
}

static uint32_t native_properties(const sxml_function_entry *entry) {
    return entry->entry_kind == SXML_FUNCTION_ENTRY_KIND_NATIVE &&
                   entry->native_function != NULL
               ? entry->native_function->properties
               : 0U;
}

/* The parameter type of argument argument_index, item()* beyond the
   entry's list (which has one per argument). A constructor function's
   entry gives xs:anyAtomicType? (XPath 4.0, section 4.5.1.3). */
static sxml_sequence_type parameter_type_of(const sxml_function_entry *entry,
                                            size_t argument_index) {
    if (argument_index < entry->parameter_types.sequence_type_count) {
        return entry->parameter_types.sequence_types[argument_index];
    }
    return (sxml_sequence_type){
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
        .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE};
}

/* A function to find by its resolved name. */
typedef struct function_lookup {
    sxml_name_identifier function_name;
    size_t arity;
} function_lookup;

/* The one parameter of every constructor function (XPath 4.0, section
   4.5.1.3, "Constructor Functions"): xs:T($value as xs:anyAtomicType? :=
   .), so that a keyword argument can name it and a call or reference
   leaving it out takes the context value. */
static const sxml_function_parameter constructor_parameters[] = {
    {.parameter_name = SXML_BYTE_VIEW_INITIALIZER("value"),
     .parameter_type = SXML_BYTE_VIEW_INITIALIZER("xs:anyAtomicType?"),
     .parameter_default = SXML_PARAMETER_DEFAULT_CONTEXT_VALUE}};

/* The entry of a constructor function of arity 0: the parameter is left
   out, so the signature has none; calls and references supply the
   context value (D113). */
static sxml_status make_focus_constructor_entry(sxml_xpath_lowerer *state,
                                                sxml_function_entry *entry) {
    sxml_function_entry found = *entry;
    found.parameter_types = (sxml_sequence_type_view){
        .sequence_types = NULL, .sequence_type_count = 0};
    sxml_status status = sxml_type_registry_register_item_type(
        state->type_registry,
        &(sxml_type_description){
            .variety = SXML_TYPE_VARIETY_FUNCTION,
            .variety_details = {.function_type = {.is_any_function = false,
                                                  .parameter_types =
                                                      found.parameter_types,
                                                  .result_type =
                                                      found.result_type}}},
        &found.signature);
    if (status == SXML_STATUS_OK) {
        *entry = found;
    }
    return status;
}

/* The function table's function, else a constructor function of an
   in-scope schema type. */
static sxml_status find_function_or_constructor(sxml_xpath_lowerer *state,
                                                const sxml_function_query *query,
                                                sxml_function_entry *entry) {
    sxml_status status =
        sxml_xpath_find_function(state->static_context->function_table, query, entry);
    if (status == SXML_STATUS_OK && entry->entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE) {
        /* XPath 4.0, 4.5.1.3: the constructor functions of the in-scope
           schema types (D174). */
        status = sxml_schema_scope_find_constructor(
            &(sxml_schema_scope_constructor_request){
                .schemas = state->static_context->unit_static_context.in_scope_schemas,
                .type_registry = state->type_registry,
                .query = query},
            entry);
    }
    return status;
}

static sxml_status find_function(sxml_xpath_lowerer *state, function_lookup lookup,
                                 sxml_function_entry *entry) {
    if (lookup.function_name.index == 0) {
        *entry = (sxml_function_entry){
            .entry_kind = SXML_FUNCTION_ENTRY_KIND_NONE};
        return SXML_STATUS_OK;
    }
    sxml_status status = find_function_or_constructor(
        state,
        &(sxml_function_query){.function_name = lookup.function_name,
                               .arity = lookup.arity},
        entry);
    if (status == SXML_STATUS_OK &&
        entry->entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE && lookup.arity == 0) {
        /* XPath 4.0, section 4.5.1.3: a constructor function's argument
           defaults to the context value, so xs:T() is a call too. */
        status = find_function_or_constructor(
            state,
            &(sxml_function_query){.function_name = lookup.function_name,
                                   .arity = 1},
            entry);
        if (status == SXML_STATUS_OK &&
            entry->entry_kind == SXML_FUNCTION_ENTRY_KIND_CONSTRUCTOR) {
            entry->parameters = (sxml_function_parameter_view){
                .function_parameters = constructor_parameters,
                .function_parameter_count = 1};
            return make_focus_constructor_entry(state, entry);
        }
        if (status == SXML_STATUS_OK) {
            *entry = (sxml_function_entry){
                .entry_kind = SXML_FUNCTION_ENTRY_KIND_NONE};
        }
        return status;
    }
    if (status == SXML_STATUS_OK &&
        entry->entry_kind == SXML_FUNCTION_ENTRY_KIND_CONSTRUCTOR &&
        entry->parameters.function_parameter_count == 0) {
        entry->parameters = (sxml_function_parameter_view){
            .function_parameters = constructor_parameters,
            .function_parameter_count = 1};
    }
    return status;
}

/* The context value read for a parameter whose default is the context
   value: fn:string(.) when the parameter says so
   (sxml_function_parameter.defaults_to_string_value; F&O 4.0,
   fn:string-length and fn:normalize-space), else . itself. */
typedef struct context_default {
    sxml_xpath_lowering_block *block;
    sxml_ast_node_index node;
    const sxml_function_parameter *parameter;
} context_default;

/* A context slot can be absent only at evaluation time, for example
   the global context of a streamed stylesheet. Catch only its read. */
static sxml_status guard_context_default(sxml_xpath_lowerer *state, context_default request,
                                         sxml_ir_atom *atom) {
    sxml_ir_expression_index body = {0};
    sxml_status status = sxml_xpath_lowerer_add_expression(
        state, (sxml_xpath_lowering_expression_to_add){
                   .node = request.node,
                   .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_ATOM, .atom = *atom}},
        &body);
    sxml_name_test test = {.name_test_kind = SXML_NAME_TEST_KIND_EXPANDED_NAME};
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_intern_name(
            state->name_pool,
            &(sxml_name_request){.namespace_uri = {.index = SXML_NAMESPACE_ERRORS},
                                 .local_name = SXML_BYTE_VIEW_FROM_LITERAL("XPDY0002")},
            &test.expanded_name);
    }
    sxml_ir_catch_clause clause = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_name_tests(
            state->unit, (sxml_ir_name_test_view){.name_tests = &test, .name_test_count = 1},
            &clause.error_tests);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_slot(state, &clause.error_details);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_empty_sequence(state, request.node, &clause.handler);
    }
    sxml_ir_catch_clause_list clauses = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_catch_clauses(
            state->unit,
            (sxml_ir_catch_clause_view){.catch_clauses = &clause, .catch_clause_count = 1},
            &clauses);
    }
    sxml_ir_expression_index guarded = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state, (sxml_xpath_lowering_expression_to_add){
                       .node = request.node,
                       .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_TRY_CATCH,
                                      .try_catch = {.body = body, .catch_clauses = clauses}}},
            &guarded);
    }
    return status == SXML_STATUS_OK
               ? bind_in_block(state, (binding_request){.block = request.block, .expression = guarded},
                               atom)
               : status;
}

static sxml_status read_context_default(sxml_xpath_lowerer *state, context_default request,
                                        sxml_ir_atom *atom) {
    const bool is_optional = request.parameter != NULL && request.parameter->is_empty_without_focus;
    if (is_optional && state->function->focus->kind == SXML_XPATH_LOWERING_FOCUS_KIND_ABSENT) {
        sxml_ir_expression_index empty = {0};
        const sxml_status status = sxml_xpath_lowerer_add_empty_sequence(state, request.node, &empty);
        return status == SXML_STATUS_OK
                   ? bind_in_block(state, (binding_request){.block = request.block, .expression = empty},
                                   atom)
                   : status;
    }
    sxml_ir_atom value = {0};
    sxml_status status = sxml_xpath_lowerer_read_focus(
        state,
        (sxml_xpath_lowering_focus_read){.block = request.block,
                                         .node = request.node,
                                         .part = SXML_XPATH_LOWERING_FOCUS_PART_VALUE},
        &value);
    if (status == SXML_STATUS_OK && is_optional &&
        (state->function->focus->kind == SXML_XPATH_LOWERING_FOCUS_KIND_SLOTS ||
         value.atom_kind == SXML_IR_ATOM_KIND_GLOBAL_VARIABLE)) {
        status = guard_context_default(state, request, &value);
    }
    if (status != SXML_STATUS_OK || request.parameter == NULL ||
        !request.parameter->defaults_to_string_value) {
        *atom = value;
        return status;
    }
    sxml_name_identifier string_name = {0};
    status = sxml_name_pool_intern_name(
        state->name_pool,
        &(sxml_name_request){
            .namespace_uri = sxml_well_known_namespace_identifier(SXML_NAMESPACE_FUNCTIONS),
            .local_name = SXML_BYTE_VIEW_FROM_LITERAL("string")},
        &string_name);
    sxml_function_entry entry = {0};
    if (status == SXML_STATUS_OK) {
        status = find_function(state, (function_lookup){.function_name = string_name, .arity = 1},
                               &entry);
    }
    if (status == SXML_STATUS_OK && entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE) {
        status = SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_ir_atom argument = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_coerce_atom(
            state,
            (sxml_xpath_lowering_coercion_request){.block = request.block,
                                                   .node = request.node,
                                                   .value = value,
                                                   .sequence_type = parameter_type_of(&entry, 0),
                                                   .role = SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT},
            &argument);
    }
    sxml_ir_atom_list arguments = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_atoms(
            state->unit, (sxml_ir_atom_view){.atoms = &argument, .atom_count = 1}, &arguments);
    }
    sxml_ir_expression call = {0};
    if (status == SXML_STATUS_OK) {
        status = make_entry_call(state,
                                 &(entry_call){.entry = &entry,
                                               .arguments = arguments,
                                               .module_number =
                                                   state->static_context->ir_module_number},
                                 &call);
    }
    sxml_ir_expression_index expression = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){.node = request.node, .expression = call},
            &expression);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = request.block,
                                                      .expression = expression},
            atom);
    }
    return status;
}

/* The name identifier of a function name node, or 0 when the name was
   never interned (then no function has it). */
static sxml_status resolve_function_name(sxml_xpath_lowerer *state,
                                         sxml_ast_node_index name_node,
                                         sxml_name_identifier *name) {
    sxml_xpath_resolved_name resolved = {0};
    sxml_status status = sxml_xpath_resolve_name(
        &(sxml_xpath_name_request){.ast = state->ast,
                                   .name_node = name_node,
                                   .name_role = SXML_XPATH_NAME_ROLE_FUNCTION,
                                   .static_context = state->static_context,
                                   .error_record = state->error_record},
        &resolved);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_name_identifier found = {.index = 0};
    (void)sxml_name_pool_find_name(
        state->name_pool,
        &(sxml_name_request){.namespace_uri = resolved.namespace_uri,
                             .local_name = resolved.local_name},
        &found);
    *name = found;
    return SXML_STATUS_OK;
}

/* A well-known function lowering itself calls (fn:root, fn:partial-apply,
   fn:string-join, fn:jvalue, array:members, map:entries, ...), looked up
   by local name in its namespace. */
typedef struct builtin_function_request {
    sxml_ast_node_index node;
    /* SXML_NAMESPACE_NONE means fn. */
    sxml_well_known_namespace function_namespace;
    sxml_byte_view local_name;
    size_t arity;
} builtin_function_request;

static sxml_status find_builtin_function(sxml_xpath_lowerer *state,
                                         builtin_function_request request,
                                         sxml_function_entry *entry) {
    sxml_name_identifier name = {.index = 0};
    (void)sxml_name_pool_find_name(
        state->name_pool,
        &(sxml_name_request){
            .namespace_uri = sxml_well_known_namespace_identifier(
                request.function_namespace == SXML_NAMESPACE_NONE
                    ? SXML_NAMESPACE_FUNCTIONS
                    : request.function_namespace),
            .local_name = request.local_name},
        &name);
    sxml_status status = find_function(
        state, (function_lookup){.function_name = name, .arity = request.arity},
        entry);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (entry->entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE) {
        return sxml_xpath_lowerer_report_unsupported(
            state, request.node,
            SXML_BYTE_VIEW_FROM_LITERAL(
                "the function table lacks a function this construct is lowered "
                "to (such as fn:root, fn:partial-apply, fn:string-join or "
                "array:members)"));
    }
    return SXML_STATUS_OK;
}

/* Emits the call of a prepared call without placeholders: coerces the
   arguments to the parameter types and makes the STATIC_CALL, or a CAST
   for a constructor function. */
typedef struct call_emission {
    sxml_xpath_lowering_block *block;
    const prepared_call *call;
    /* Coerce arguments (not for calls lowering makes of its own values). */
    bool coerces_arguments;
} call_emission;

static sxml_status emit_call(sxml_xpath_lowerer *state, call_emission request,
                             sxml_ir_expression_index *expression) {
    const prepared_call *call = request.call;
    if (call->entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_CONSTRUCTOR) {
        /* XPath 4.0, section 4.5.1.3: a constructor function call is a
           cast that accepts the empty sequence. */
        sxml_ir_cast cast = {.value = call->arguments[0].atom,
                             .target_type = call->entry.constructor_type,
                             .allows_empty = true};
        qname_folding folding = {.is_folded = false};
        sxml_status status = fold_qname_cast(state, &cast, &folding);
        if (status == SXML_STATUS_OK && !folding.is_folded) {
            status = add_cast_namespaces(state, &cast);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = call->node,
                .expression = folding.is_folded
                                  ? (sxml_ir_expression){.expression_kind =
                                                             SXML_IR_EXPRESSION_KIND_ATOM,
                                                         .atom = folding.constant}
                                  : (sxml_ir_expression){.expression_kind =
                                                             SXML_IR_EXPRESSION_KIND_CAST,
                                                         .cast = cast}},
            expression);
    }
    /* The caller's focus after the arguments (glossary `caller_focus`),
       when there is one. */
    const bool passes_focus =
        (native_properties(&call->entry) & SXML_NATIVE_FUNCTION_TAKES_CALLER_FOCUS) != 0 &&
        state->function->focus->kind != SXML_XPATH_LOWERING_FOCUS_KIND_ABSENT;
    const size_t atom_count = call->argument_count + (passes_focus ? 3U : 0U);
    void *memory = NULL;
    sxml_status status = sxml_xpath_lowerer_allocate_scratch(
        state,
        (sxml_xpath_lowering_scratch_request){.element_count = atom_count,
                          .element_size = sizeof(sxml_ir_atom),
                          .element_alignment = alignof(sxml_ir_atom)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_ir_atom *atoms = memory;
    static const sxml_xpath_lowering_focus_part focus_parts[3] = {
        SXML_XPATH_LOWERING_FOCUS_PART_VALUE, SXML_XPATH_LOWERING_FOCUS_PART_POSITION,
        SXML_XPATH_LOWERING_FOCUS_PART_SIZE};
    for (size_t part_index = 0; passes_focus && status == SXML_STATUS_OK && part_index < 3;
         part_index += 1) {
        status = sxml_xpath_lowerer_read_focus(
            state,
            (sxml_xpath_lowering_focus_read){
                .block = request.block, .node = call->node, .part = focus_parts[part_index]},
            &atoms[call->argument_count + part_index]);
    }
    for (size_t argument_index = 0;
         status == SXML_STATUS_OK && argument_index < call->argument_count;
         argument_index += 1) {
        atoms[argument_index] = call->arguments[argument_index].atom;
        if (request.coerces_arguments) {
            status = sxml_xpath_lowerer_coerce_atom(
                state,
                (sxml_xpath_lowering_coercion_request){
                    .block = request.block,
                    .node = call->node,
                    .value = call->arguments[argument_index].atom,
                    .sequence_type =
                        parameter_type_of(&call->entry, argument_index),
                    .role = SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT},
                &atoms[argument_index]);
        }
    }
    sxml_ir_atom_list arguments = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_atoms(
            state->unit,
            (sxml_ir_atom_view){.atoms = atoms, .atom_count = atom_count},
            &arguments);
    }
    sxml_xpath_lowerer_release_scratch(state, memory);
    sxml_ir_expression made = {0};
    if (status == SXML_STATUS_OK) {
        status = make_entry_call(
            state,
            &(entry_call){.entry = &call->entry,
                          .arguments = arguments,
                          .module_number = state->static_context->ir_module_number},
            &made);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_add_expression(
        state, (sxml_xpath_lowering_expression_to_add){.node = call->node, .expression = made},
        expression);
}

/*
 * A partial application of a known function (XPath 4.0, section 4.6.4):
 * the supplied arguments are coerced now and captured by a closure whose
 * parameters are the placeholders, in order, and whose body calls the
 * function. The closure has the function's name when every parameter maps
 * to a placeholder (no supplied or defaulted parameter), else none.
 */
static sxml_status emit_partial_application(sxml_xpath_lowerer *state,
                                            call_emission request,
                                            sxml_ir_expression_index *expression) {
    const prepared_call *call = request.call;
    const size_t supplied_count = call->argument_count - call->placeholder_count;
    void *types_memory = NULL;
    void *captures_memory = NULL;
    void *arguments_memory = NULL;
    sxml_status status = sxml_xpath_lowerer_allocate_scratch(
        state,
        (sxml_xpath_lowering_scratch_request){.element_count = call->placeholder_count,
                          .element_size = sizeof(sxml_sequence_type),
                          .element_alignment = alignof(sxml_sequence_type)},
        &types_memory);
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_allocate_scratch(
            state,
            (sxml_xpath_lowering_scratch_request){.element_count = supplied_count,
                              .element_size = sizeof(sxml_ir_atom),
                              .element_alignment = alignof(sxml_ir_atom)},
            &captures_memory);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_allocate_scratch(
            state,
            (sxml_xpath_lowering_scratch_request){.element_count = call->argument_count,
                              .element_size = sizeof(sxml_ir_atom),
                              .element_alignment = alignof(sxml_ir_atom)},
            &arguments_memory);
    }
    sxml_sequence_type *placeholder_types = types_memory;
    sxml_ir_atom *captured_atoms = captures_memory;
    sxml_ir_atom *body_arguments = arguments_memory;
    size_t placeholder_index = 0;
    size_t supplied_index = 0;
    for (size_t argument_index = 0;
         status == SXML_STATUS_OK && argument_index < call->argument_count;
         argument_index += 1) {
        const sxml_sequence_type parameter_type =
            parameter_type_of(&call->entry, argument_index);
        if (call->arguments[argument_index].is_placeholder) {
            const uint32_t number = call->arguments[argument_index].placeholder_number != 0
                                        ? call->arguments[argument_index].placeholder_number
                                        : (uint32_t)placeholder_index + 1U;
            placeholder_types[number - 1U] = parameter_type;
            placeholder_index += 1;
            body_arguments[argument_index] = sxml_ir_slot_atom((sxml_ir_slot){.value = number});
            continue;
        }
        sxml_ir_atom supplied = {0};
        status = sxml_xpath_lowerer_coerce_atom(
            state,
            (sxml_xpath_lowering_coercion_request){.block = request.block,
                               .node = call->node,
                               .value = call->arguments[argument_index].atom,
                               .sequence_type = parameter_type,
                               .role = SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT},
            &supplied);
        if (supplied.atom_kind == SXML_IR_ATOM_KIND_CONSTANT) {
            /* A constant needs no capture: the body passes it directly. */
            body_arguments[argument_index] = supplied;
            continue;
        }
        captured_atoms[supplied_index] = supplied;
        supplied_index += 1;
        body_arguments[argument_index] = sxml_ir_slot_atom((sxml_ir_slot){
            .value = (uint32_t)(call->placeholder_count + supplied_index)});
    }
    sxml_type_identifier signature = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_register_signature(
            state,
            (sxml_xpath_lowering_signature_request){
                .parameter_types = {.sequence_types = placeholder_types,
                                    .sequence_type_count =
                                        call->placeholder_count},
                .result_type = call->entry.result_type},
            &signature);
    }
    /* The function's own name: a native row's, whatever namespace the
       call's lexical name was looked up in first (XQuery's unprefixed
       names, 5.14.2). */
    sxml_name_identifier function_name = call->function_name;
    if (status == SXML_STATUS_OK && call->entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_NATIVE &&
        call->entry.native_function != NULL) {
        status = sxml_name_pool_intern_name(
            state->name_pool,
            &(sxml_name_request){.namespace_uri = sxml_well_known_namespace_identifier(
                                     call->entry.native_function->function_namespace),
                                 .local_name = call->entry.native_function->local_name},
            &function_name);
    }
    sxml_ir_function_index function = {0};
    if (status == SXML_STATUS_OK) {
        status = add_closure_function(
            state,
            (closure_request){
                .node = call->node,
                .function_name =
                    supplied_count == 0 &&
                            call->placeholder_count ==
                                call->entry.parameters.function_parameter_count
                        ? function_name
                        : (sxml_name_identifier){0},
                .signature = signature,
                .parameter_count = (uint32_t)call->placeholder_count,
                .captured_atoms = {.atoms = captured_atoms,
                                   .atom_count = supplied_index}},
            &function);
    }
    if (status == SXML_STATUS_OK &&
        call->entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_IR_FUNCTION) {
        /* The partial application keeps the function's annotations (F&O
           4.0, 2.5.13); both are the unit's. */
        sxml_ir_function_replacement replacement = {
            .index = function, .function = *sxml_ir_unit_get_function(state->unit, function)};
        replacement.function.function_annotations =
            sxml_ir_unit_get_function(
                state->unit, (sxml_ir_function_index){.value = call->entry.ir_function_number})
                ->function_annotations;
        status = sxml_ir_unit_replace_function(state->unit, &replacement);
    }
    sxml_ir_expression body = {0};
    if (status == SXML_STATUS_OK) {
        if (call->entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_CONSTRUCTOR) {
            body = (sxml_ir_expression){
                .expression_kind = SXML_IR_EXPRESSION_KIND_CAST,
                .cast = {.value = body_arguments[0],
                         .target_type = call->entry.constructor_type,
                         .allows_empty = true}};
            status = add_cast_namespaces(state, &body.cast);
        } else {
            sxml_ir_atom_list arguments = {0};
            status = sxml_ir_unit_add_atoms(
                state->unit,
                (sxml_ir_atom_view){.atoms = body_arguments,
                                    .atom_count = call->argument_count},
                &arguments);
            if (status == SXML_STATUS_OK) {
                status = make_entry_call(
                    state,
                    &(entry_call){.entry = &call->entry,
                                  .arguments = arguments,
                                  .module_number = state->static_context->ir_module_number},
                    &body);
            }
        }
    }
    if (status == SXML_STATUS_OK) {
        status = finish_closure(state,
                                (closure_body){.function = function,
                                               .body = body,
                                               .node = call->node},
                                expression);
    }
    sxml_xpath_lowerer_release_scratch(state, arguments_memory);
    sxml_xpath_lowerer_release_scratch(state, captures_memory);
    sxml_xpath_lowerer_release_scratch(state, types_memory);
    return status;
}

static sxml_status emit_prepared_call(sxml_xpath_lowerer *state, call_emission request,
                                      sxml_ir_expression_index *expression) {
    if (request.call->placeholder_count > 0) {
        return emit_partial_application(state, request, expression);
    }
    return emit_call(state, request, expression);
}

/* A call of a well-known function on atoms, its arguments coerced, bound
   in block (lowering's own calls: fn:jvalue for "for member", map:entries
   for "for key/value", fn:items-at for a destructuring let, ...). */
#define BUILTIN_CALL_MAXIMUM_ARGUMENT_COUNT 3U

typedef struct builtin_call_request {
    builtin_function_request function;
    sxml_xpath_lowering_block *block;
    sxml_ir_atom_view arguments;
} builtin_call_request;

static sxml_status bind_builtin_call(sxml_xpath_lowerer *state,
                                     const builtin_call_request *request,
                                     sxml_ir_atom *atom) {
    if (request->arguments.atom_count > BUILTIN_CALL_MAXIMUM_ARGUMENT_COUNT ||
        request->arguments.atom_count != request->function.arity) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_function_entry entry = {0};
    sxml_status status =
        find_builtin_function(state, request->function, &entry);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    call_argument arguments[BUILTIN_CALL_MAXIMUM_ARGUMENT_COUNT] = {
        {.is_placeholder = false, .atom = {0}},
        {.is_placeholder = false, .atom = {0}},
        {.is_placeholder = false, .atom = {0}}};
    for (size_t argument_index = 0;
         argument_index < request->arguments.atom_count; argument_index += 1) {
        arguments[argument_index].atom =
            request->arguments.atoms[argument_index];
    }
    const prepared_call call = {.node = request->function.node,
                                .entry = entry,
                                .arguments = arguments,
                                .argument_count = request->arguments.atom_count,
                                .placeholder_count = 0};
    sxml_ir_expression_index expression = {0};
    status = emit_call(state,
                       (call_emission){.block = request->block,
                                       .call = &call,
                                       .coerces_arguments = true},
                       &expression);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return bind_in_block(
        state,
        (binding_request){.block = request->block, .expression = expression},
        atom);
}

/* ------------------------------------- XPath 1.0 compatibility mode */

/* A call of an internal row of src/xpath_compatibility_internal.h on
   atoms, bound in block (XPath 1.0 compatibility mode, D197). */
typedef struct compatible_call {
    sxml_ast_node_index node;
    sxml_xpath_lowering_block *block;
    const sxml_native_function *native_function;
    sxml_ir_atom_view arguments;
} compatible_call;

static sxml_status bind_compatible_call(sxml_xpath_lowerer *state,
                                        const compatible_call *request,
                                        sxml_ir_atom *atom) {
    sxml_ir_atom_list arguments = {0};
    sxml_status status = sxml_ir_unit_add_atoms(state->unit, request->arguments, &arguments);
    sxml_ir_expression_index call = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = request->node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_STATIC_CALL,
                    .static_call = {.target = {.target_kind = SXML_IR_FUNCTION_TARGET_KIND_NATIVE,
                                               .native_function = request->native_function},
                                    .arguments = arguments,
                                    .module_number = state->static_context->ir_module_number}}},
            &call);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return bind_in_block(state, (binding_request){.block = request->block, .expression = call},
                         atom);
}

/* The row that converts an argument for a parameter of type parameter_type
   (XPath 4.0, section 3.4.1): NULL when the occurrence allows more than
   one item, so no rule applies. fn:concat takes each argument as
   xs:string($v[1]) (F&O 4.0, fn:concat). */
typedef struct compatible_parameter {
    const sxml_function_entry *entry;
    sxml_sequence_type parameter_type;
} compatible_parameter;

static const sxml_native_function *
compatible_argument_row(const compatible_parameter *parameter) {
    const sxml_native_function *native = parameter->entry->native_function;
    if (native != NULL && native->function_namespace == SXML_NAMESPACE_FUNCTIONS &&
        sxml_byte_view_equals(native->local_name, SXML_BYTE_VIEW_FROM_LITERAL("concat"))) {
        return &sxml_xpath_compatible_optional_string_function;
    }
    const sxml_occurrence occurrence = parameter->parameter_type.occurrence;
    if (occurrence != SXML_OCCURRENCE_EXACTLY_ONE && occurrence != SXML_OCCURRENCE_ZERO_OR_ONE) {
        return NULL;
    }
    const bool is_optional = occurrence == SXML_OCCURRENCE_ZERO_OR_ONE;
    switch (parameter->parameter_type.item_type.index) {
    case SXML_TYPE_XS_STRING:
        return is_optional ? &sxml_xpath_compatible_optional_string_function
                           : &sxml_xpath_compatible_string_function;
    case SXML_TYPE_XS_DOUBLE:
        return is_optional ? &sxml_xpath_compatible_optional_double_function
                           : &sxml_xpath_compatible_double_function;
    default:
        return &sxml_xpath_compatible_first_item_function;
    }
}

/* The arguments the source supplies to a static call of a built-in
   function, converted by 3.4.1 in block. Not for partial applications,
   dynamic calls or calls of stylesheet and declared functions (XPath
   4.0, section 3.4.1, the note; XSLT 4.0, 10.3.2). */
typedef struct compatible_arguments {
    sxml_ast_node_index node;
    sxml_xpath_lowering_block *block;
    const sxml_function_entry *entry;
    call_argument *arguments;
    const bool *is_supplied;
    size_t arity;
} compatible_arguments;

static sxml_status convert_compatible_arguments(sxml_xpath_lowerer *state,
                                                const compatible_arguments *request) {
    if (request->entry->entry_kind != SXML_FUNCTION_ENTRY_KIND_NATIVE) {
        return SXML_STATUS_OK;
    }
    sxml_status status = SXML_STATUS_OK;
    for (size_t argument_index = 0; status == SXML_STATUS_OK && argument_index < request->arity;
         argument_index += 1) {
        call_argument *argument = &request->arguments[argument_index];
        if (!request->is_supplied[argument_index] || argument->is_placeholder) {
            continue;
        }
        const compatible_parameter parameter = {
            .entry = request->entry,
            .parameter_type = parameter_type_of(request->entry, argument_index)};
        const sxml_native_function *row = compatible_argument_row(&parameter);
        if (row == NULL) {
            continue;
        }
        const sxml_ir_atom value = argument->atom;
        status = bind_compatible_call(
            state,
            &(compatible_call){.node = request->node,
                               .block = request->block,
                               .native_function = row,
                               .arguments = {.atoms = &value, .atom_count = 1}},
            &argument->atom);
    }
    return status;
}

/* The parameter index named by a keyword argument, or SIZE_MAX. */
static size_t find_parameter(const sxml_function_entry *entry,
                             sxml_byte_view parameter_name) {
    for (size_t parameter_index = 0;
         parameter_index < entry->parameters.function_parameter_count;
         parameter_index += 1) {
        if (sxml_byte_view_equals(
                entry->parameters.function_parameters[parameter_index]
                    .parameter_name,
                parameter_name)) {
            return parameter_index;
        }
    }
    return SIZE_MAX;
}

/*
 * XSLT's context functions (glossary `context_function`, D152): in XSLT,
 * fn:current-group(), fn:current-grouping-key(), fn:current-merge-group()
 * and fn:current-merge-key() read the variable of the same local name in
 * the XSLT namespace that the instruction binding the value put in scope
 * (xsl:for-each-group, xsl:merge; src/xslt_lower_group.c). XTSE0080
 * keeps that namespace out of the names of the stylesheet's variables.
 * Where none is in scope in the current function (outside the
 * instruction) the current group and grouping key can come from the
 * caller's tunnel parameters. Otherwise absent values raise the
 * function's error when evaluated (XSLT 4.0, 14.2, 15.5).
 */
typedef struct context_function {
    const char *local_name;
    const char *absent_code;
    const char *description;
    bool is_grouping_context;
} context_function;

static const context_function context_functions[] = {
    {.local_name = "current-group",
     .absent_code = "XTDE1061",
     .is_grouping_context = true,
     .description = "There is no current group (XSLT 4.0, 14.2.1)"},
    {.local_name = "current-grouping-key",
     .absent_code = "XTDE1071",
     .is_grouping_context = true,
     .description = "There is no current grouping key (XSLT 4.0, 14.2.2)"},
    {.local_name = "current-merge-group",
     .absent_code = "XTDE3480",
     .description = "There is no current merge group (XSLT 4.0, 15.5.1)"},
    {.local_name = "current-merge-key",
     .absent_code = "XTDE3510",
     .description = "There is no current merge key (XSLT 4.0, 15.5.3)"},
    {.local_name = "current-merge-key-array",
     .absent_code = "XTDE3510",
     .description = "There is no current merge key (XSLT 4.0, 15.5.2)"},
};

/* fn:current-merge-group($source) is map:get of the map of merge sources
   to their items in the current merge group, the variable
   Q{XSLT}current-merge-sources (15.5.1). */
static const context_function merge_sources_function = {
    .local_name = "current-merge-sources",
    .absent_code = "XTDE3480",
    .description = "There is no current merge group (XSLT 4.0, 15.5.1)"};

#define CONTEXT_FUNCTION_COUNT (sizeof(context_functions) / sizeof(context_functions[0]))

/* The context function a call with no arguments of the name at
   name_node is, or NULL. */
static const context_function *find_context_function(sxml_xpath_lowerer *state,
                                                     sxml_ast_node_index name_node) {
    sxml_xpath_resolved_name resolved = {0};
    if (state->language != SXML_LANGUAGE_XSLT ||
        sxml_xpath_resolve_name(
            &(sxml_xpath_name_request){.ast = state->ast,
                                       .name_node = name_node,
                                       .name_role = SXML_XPATH_NAME_ROLE_FUNCTION,
                                       .static_context = state->static_context,
                                       .error_record = state->error_record},
            &resolved) != SXML_STATUS_OK ||
        resolved.namespace_uri.index != SXML_NAMESPACE_FUNCTIONS) {
        return NULL;
    }
    for (size_t function_index = 0; function_index < CONTEXT_FUNCTION_COUNT;
         function_index += 1) {
        if (sxml_byte_view_equals(
                resolved.local_name,
                sxml_byte_view_from_c_string(context_functions[function_index].local_name))) {
            return &context_functions[function_index];
        }
    }
    return NULL;
}

/* The atom of a context function's variable in scope in the current
   function; false when the value is absent (no such variable, or one
   bound to NONE: an instruction that makes it absent, 14.2.2). */
static bool find_context_value(const sxml_xpath_lowerer *state, const context_function *function,
                               sxml_ir_atom *atom) {
    sxml_name_identifier variable_name = {0};
    if (!sxml_name_pool_find_name(
            state->name_pool,
            &(sxml_name_request){.namespace_uri = {.index = SXML_NAMESPACE_XSLT},
                                 .local_name = sxml_byte_view_from_c_string(function->local_name)},
            &variable_name)) {
        return false;
    }
    for (size_t entry_number = state->scope_entry_count; entry_number > 0; entry_number -= 1) {
        const sxml_xpath_lowering_scope_entry *entry = &state->scope_entries[entry_number - 1];
        if (entry->variable_name.index == variable_name.index) {
            if (entry->function_level != state->function->function_level ||
                entry->atom.atom_kind == SXML_IR_ATOM_KIND_NONE) {
                return false;
            }
            *atom = entry->atom;
            return true;
        }
    }
    return false;
}

/* The RAISE of a context function whose value is absent. */
static sxml_ir_expression absent_context_raise(const context_function *function) {
    return (sxml_ir_expression){
        .expression_kind = SXML_IR_EXPRESSION_KIND_RAISE,
        .raise = {.error_status = SXML_STATUS_DYNAMIC_ERROR,
                  .error_code = {.namespace_uri =
                                     SXML_BYTE_VIEW_FROM_LITERAL(SXML_ERROR_NAMESPACE_URI),
                                 .local_name = sxml_byte_view_from_c_string(function->absent_code),
                                 .namespace_prefix = SXML_BYTE_VIEW_FROM_LITERAL("err")},
                  .description = sxml_byte_view_from_c_string(function->description)}};
}

/* The value of a context function call: its variable's atom, or a RAISE
   of its error. */
typedef struct context_call {
    sxml_ast_node_index node;
    const context_function *function;
} context_call;

/* A tunneled grouping value is an array with a single member. An absent
   value is the empty sequence, which selects the function's error. */
typedef struct received_grouping_value {
    context_call call;
    sxml_ir_atom value;
    sxml_ir_slot test_slot;
} received_grouping_value;

static sxml_status read_received_grouping_value(sxml_xpath_lowerer *state,
                                                 received_grouping_value received,
                                                 sxml_ir_expression *expression) {
    const sxml_ast_node_index node = received.call.node;
    sxml_ir_expression_index present = {0};
    sxml_status status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_INSTANCE_OF,
                           .type_test = {
                               .value = received.value,
                               .sequence_type = {
                                   .item_type = sxml_builtin_type_identifier(SXML_TYPE_ARRAY),
                                   .occurrence = SXML_OCCURRENCE_EXACTLY_ONE}}}},
        &present);
    sxml_ir_atom one = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_item_constant(
            state, sxml_atomic_item_from_integer(1), &one);
    }
    sxml_ir_expression_index value = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_LOOKUP,
                               .lookup = {.value = received.value, .key = one}}},
            &value);
    }
    sxml_ir_expression_index absent = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = node, .expression = absent_context_raise(received.call.function)},
            &absent);
    }
    sxml_ir_expression_index conditional = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_CONDITIONAL,
                               .conditional = {
                                   .condition = sxml_ir_slot_atom(received.test_slot),
                                   .then_branch = value,
                                   .else_branch = absent}}},
            &conditional);
    }
    if (status == SXML_STATUS_OK) {
        *expression = (sxml_ir_expression){
            .expression_kind = SXML_IR_EXPRESSION_KIND_LET,
            .let = {.variable = received.test_slot, .bound_expression = present, .body = conditional}};
    }
    return status;
}

static sxml_status lower_context_function(sxml_xpath_lowerer *state, context_call call,
                                          sxml_ir_expression_index *expression) {
    sxml_ir_expression value = absent_context_raise(call.function);
    sxml_ir_atom atom = {0};
    sxml_xpath_lowering_block block = {0};
    sxml_status status = SXML_STATUS_OK;
    if (find_context_value(state, call.function, &atom)) {
        value = (sxml_ir_expression){.expression_kind = SXML_IR_EXPRESSION_KIND_ATOM, .atom = atom};
    } else if (call.function->is_grouping_context) {
        status = read_context_variable(
            state, (context_variable_read){
                       .parameter_name = sxml_byte_view_from_c_string(call.function->local_name),
                       .block = &block,
                       .node = call.node,
                       .leaves_missing_unbound = true},
            &atom);
        if (status == SXML_STATUS_OK && atom.atom_kind != SXML_IR_ATOM_KIND_NONE) {
            sxml_ir_slot test_slot = {0};
            status = sxml_xpath_lowerer_add_slot(state, &test_slot);
            if (status == SXML_STATUS_OK) {
                status = read_received_grouping_value(
                    state,
                    (received_grouping_value){.call = call, .value = atom, .test_slot = test_slot},
                    &value);
            }
        }
    }
    sxml_ir_expression_index result = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state, (sxml_xpath_lowering_expression_to_add){.node = call.node, .expression = value},
            &result);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state, (sxml_xpath_lowering_block_result){.block = block, .result = result}, expression);
    }
    return status;
}

/*
 * fn:current-output-uri in XSLT (XSLT 4.0, 26.3.1): "The current output
 * URI is cleared (set to absent) while evaluating stylesheet functions,
 * ... global variables, stylesheet parameters, and patterns": the XSLT
 * lowering puts Q{XSLT}current-output-uri in scope, bound to NONE, in
 * those functions (sxml_xpath_lowerer_clear_output_uri), where a call is
 * the empty sequence. current-output-uri#0 "retains the value of the
 * current output URI within its captured context" (4.0): a closure of
 * the value the call gives where the reference is evaluated.
 */
static bool is_current_output_uri(sxml_xpath_lowerer *state, sxml_ast_node_index name_node) {
    sxml_xpath_resolved_name resolved = {0};
    return state->language == SXML_LANGUAGE_XSLT &&
           sxml_xpath_resolve_name(
               &(sxml_xpath_name_request){.ast = state->ast,
                                          .name_node = name_node,
                                          .name_role = SXML_XPATH_NAME_ROLE_FUNCTION,
                                          .static_context = state->static_context,
                                          .error_record = state->error_record},
               &resolved) == SXML_STATUS_OK &&
           resolved.namespace_uri.index == SXML_NAMESPACE_FUNCTIONS &&
           sxml_byte_view_equals(resolved.local_name,
                                 SXML_BYTE_VIEW_FROM_LITERAL("current-output-uri"));
}

static sxml_status push_cleared_output_uri(sxml_xpath_lowerer *lowerer) {
    sxml_name_identifier name = {0};
    sxml_status status = sxml_name_pool_intern_name(
        lowerer->name_pool,
        &(sxml_name_request){.namespace_uri = {.index = SXML_NAMESPACE_XSLT},
                             .local_name = SXML_BYTE_VIEW_FROM_LITERAL("current-output-uri")},
        &name);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_push_variable(
        lowerer, (sxml_xpath_lowering_scope_entry){.variable_name = name,
                                                   .function_level = lowerer->function->function_level,
                                                   .atom = {.atom_kind = SXML_IR_ATOM_KIND_NONE}});
}

sxml_status sxml_xpath_lowerer_clear_output_uri(sxml_xpath_lowerer *lowerer) {
    const sxml_status status = push_cleared_output_uri(lowerer);
    /* 17.2.2: no captured groups in those functions either; the entry
       hides what an enclosing template has in scope (D262). */
    return status == SXML_STATUS_OK
               ? sxml_xpath_lowerer_receive_context_variables(
                     lowerer, (sxml_ir_atom){.atom_kind = SXML_IR_ATOM_KIND_NONE})
               : status;
}

sxml_status sxml_xpath_lowerer_receive_context_variables(sxml_xpath_lowerer *lowerer,
                                                         sxml_ir_atom received) {
    sxml_name_identifier name = {0};
    const sxml_status status = sxml_name_pool_intern_name(
        lowerer->name_pool,
        &(sxml_name_request){
            .namespace_uri = {.index = SXML_NAMESPACE_XSLT},
            .local_name = SXML_BYTE_VIEW_FROM_LITERAL(SXML_XPATH_CONTEXT_VARIABLES_LOCAL_NAME)},
        &name);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_push_variable(
        lowerer, (sxml_xpath_lowering_scope_entry){.variable_name = name,
                                                   .function_level = lowerer->function->function_level,
                                                   .atom = received});
}

bool sxml_xpath_lowerer_is_output_uri_cleared(const sxml_xpath_lowerer *state) {
    sxml_name_identifier variable_name = {0};
    if (!sxml_name_pool_find_name(
            state->name_pool,
            &(sxml_name_request){.namespace_uri = {.index = SXML_NAMESPACE_XSLT},
                                 .local_name = SXML_BYTE_VIEW_FROM_LITERAL("current-output-uri")},
            &variable_name)) {
        return false;
    }
    for (size_t entry_number = state->scope_entry_count; entry_number > 0; entry_number -= 1) {
        if (state->scope_entries[entry_number - 1].variable_name.index == variable_name.index) {
            return true;
        }
    }
    return false;
}

/* current-output-uri#0: in a block, the call's value, then the closure
   that returns it; where the URI is cleared, a closure of (). */
typedef struct output_uri_reference {
    sxml_ast_node_index node;
    sxml_name_identifier name;
} output_uri_reference;

/* In a template function, whether the caller cleared the current output
   URI (D262): the received tunnel parameters' entry
   Q{XSLT}current-output-uri (true), bound in block; NONE outside a
   template function. */
static sxml_status bind_received_output_uri_mark(sxml_xpath_lowerer *state,
                                                 sxml_xpath_lowering_block *block,
                                                 sxml_ir_atom *mark) {
    mark->atom_kind = SXML_IR_ATOM_KIND_NONE;
    sxml_name_identifier name = {0};
    sxml_status status = sxml_name_pool_intern_name(
        state->name_pool,
        &(sxml_name_request){.namespace_uri = {.index = SXML_NAMESPACE_XSLT},
                             .local_name = SXML_BYTE_VIEW_FROM_LITERAL("current-output-uri")},
        &name);
    sxml_xpath_context_variable_lookup lookup;
    if (status == SXML_STATUS_OK) {
        sxml_xpath_lowerer_find_context_variable(state, name, &lookup);
    }
    if (status != SXML_STATUS_OK || lookup.received.atom_kind == SXML_IR_ATOM_KIND_NONE) {
        return status;
    }
    sxml_item key = {.representation = 0};
    status = sxml_atomic_item_make(
        state->item_heap,
        &(sxml_atomic_item_request){
            .type = sxml_builtin_type_identifier(SXML_TYPE_XS_QNAME),
            .datum = {.datum_kind = SXML_DATUM_KIND_QNAME,
                      .datum_details = {.qname = {.expanded_name = name,
                                                  .namespace_prefix = {.index = 0}}}}},
        &key);
    sxml_ir_atom key_atom = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_item_constant(state, key, &key_atom);
    }
    sxml_ir_expression_index lookup_expression = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = {0},
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_LOOKUP,
                               .lookup = {.value = lookup.received, .key = key_atom}}},
            &lookup_expression);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_bind_expression(
        state,
        (sxml_xpath_lowering_expression_in_block){.block = block, .expression = lookup_expression},
        mark);
}

/* The current output URI where it is not cleared lexically, bound in
   block: fn:current-output-uri(), or () where the caller of the template
   function cleared it (26.3.1: it stays cleared in templates a stylesheet
   function calls). */
typedef struct output_uri_value {
    sxml_ast_node_index node;
    sxml_name_identifier name;
    sxml_xpath_lowering_block *block;
} output_uri_value;

static sxml_status bind_output_uri_value(sxml_xpath_lowerer *state, output_uri_value request,
                                         sxml_ir_atom *value) {
    sxml_function_entry entry = {0};
    sxml_status status =
        find_function(state, (function_lookup){.function_name = request.name, .arity = 0}, &entry);
    sxml_ir_expression call = {0};
    if (status == SXML_STATUS_OK && entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE) {
        status = SXML_STATUS_INVALID_ARGUMENT;
    }
    if (status == SXML_STATUS_OK) {
        status = make_entry_call(
            state,
            &(entry_call){.entry = &entry,
                          .arguments = {0},
                          .module_number = state->static_context->ir_module_number},
            &call);
    }
    sxml_ir_expression_index call_index = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state, (sxml_xpath_lowering_expression_to_add){.node = request.node, .expression = call},
            &call_index);
    }
    sxml_ir_atom mark = {.atom_kind = SXML_IR_ATOM_KIND_NONE};
    if (status == SXML_STATUS_OK) {
        status = bind_received_output_uri_mark(state, request.block, &mark);
    }
    sxml_ir_expression_index empty = {0};
    if (status == SXML_STATUS_OK && mark.atom_kind != SXML_IR_ATOM_KIND_NONE) {
        status = sxml_xpath_lowerer_add_empty_sequence(state, request.node, &empty);
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_add_expression(
                state,
                (sxml_xpath_lowering_expression_to_add){
                    .node = request.node,
                    .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_CONDITIONAL,
                                   .conditional = {.condition = mark,
                                                   .then_branch = empty,
                                                   .else_branch = call_index}}},
                &call_index);
        }
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_bind_expression(
        state,
        (sxml_xpath_lowering_expression_in_block){.block = request.block, .expression = call_index},
        value);
}

static sxml_status lower_output_uri_reference(sxml_xpath_lowerer *state,
                                              output_uri_reference reference,
                                              sxml_ir_expression_index *expression) {
    const bool is_cleared = sxml_xpath_lowerer_is_output_uri_cleared(state);
    sxml_xpath_lowering_block block = {.first = {0}, .open_let = {0}};
    sxml_ir_atom value = {0};
    sxml_status status = SXML_STATUS_OK;
    if (!is_cleared) {
        status = bind_output_uri_value(
            state,
            (output_uri_value){.node = reference.node, .name = reference.name, .block = &block},
            &value);
    }
    sxml_type_identifier signature = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_register_signature(
            state,
            (sxml_xpath_lowering_signature_request){
                .parameter_types = {.sequence_types = NULL, .sequence_type_count = 0},
                .result_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_ANY_URI),
                                .occurrence = SXML_OCCURRENCE_ZERO_OR_ONE}},
            &signature);
    }
    sxml_ir_function_index function = {0};
    if (status == SXML_STATUS_OK) {
        status = add_closure_function(
            state,
            (closure_request){.node = reference.node,
                              .function_name = reference.name,
                              .signature = signature,
                              .parameter_count = 0,
                              .captured_atoms = {.atoms = &value,
                                                 .atom_count = is_cleared ? 0U : 1U}},
            &function);
    }
    sxml_ir_expression_index closure = {0};
    if (status == SXML_STATUS_OK) {
        status = finish_closure(
            state,
            (closure_body){
                .function = function,
                .body = is_cleared
                            ? (sxml_ir_expression){.expression_kind =
                                                       SXML_IR_EXPRESSION_KIND_SEQUENCE,
                                                   .sequence = {0}}
                            : (sxml_ir_expression){.expression_kind = SXML_IR_EXPRESSION_KIND_ATOM,
                                                   .atom = sxml_ir_slot_atom(
                                                       (sxml_ir_slot){.value = 1})},
                .node = reference.node},
            &closure);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_finish_block(
        state, (sxml_xpath_lowering_block_result){.block = block, .result = closure}, expression);
}

/* A reference to a context function: a closure of arity 0 that returns
   the value captured when the reference is evaluated (XSLT 4.0, 14.2.1:
   current-group#0 retains the current group), or raises its error. */
typedef struct context_reference {
    sxml_ast_node_index node;
    const context_function *function;
    sxml_name_identifier name;
} context_reference;

static sxml_status lower_context_function_reference(sxml_xpath_lowerer *state,
                                                    context_reference reference,
                                                    sxml_ir_expression_index *expression) {
    sxml_ir_atom value = {0};
    const bool is_present = find_context_value(state, reference.function, &value);
    sxml_xpath_lowering_block block = {0};
    sxml_status status = SXML_STATUS_OK;
    if (!is_present && reference.function->is_grouping_context) {
        status = read_context_variable(
            state,
            (context_variable_read){
                .parameter_name = sxml_byte_view_from_c_string(reference.function->local_name),
                .block = &block,
                .node = reference.node,
                .leaves_missing_unbound = true},
            &value);
    }
    sxml_type_identifier signature = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_register_signature(
            state,
            (sxml_xpath_lowering_signature_request){
                .parameter_types = {.sequence_types = NULL, .sequence_type_count = 0},
                .result_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
                                .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}},
            &signature);
    }
    const bool captures_value = value.atom_kind != SXML_IR_ATOM_KIND_NONE;
    const bool captures_tunnel_value = !is_present && captures_value;
    sxml_ir_function_index function = {0};
    if (status == SXML_STATUS_OK) {
        status = add_closure_function(
            state,
            (closure_request){.node = reference.node,
                              .function_name = reference.name,
                              .signature = signature,
                              .parameter_count = 0,
                              .captured_atoms = {.atoms = &value,
                                                 .atom_count = captures_value ? 1U : 0U}},
            &function);
    }
    sxml_ir_expression body = absent_context_raise(reference.function);
    const sxml_ir_atom captured = sxml_ir_slot_atom((sxml_ir_slot){.value = 1});
    if (status == SXML_STATUS_OK && is_present) {
        body = (sxml_ir_expression){.expression_kind = SXML_IR_EXPRESSION_KIND_ATOM,
                                    .atom = captured};
    } else if (status == SXML_STATUS_OK && captures_tunnel_value) {
        status = read_received_grouping_value(
            state,
            (received_grouping_value){
                .call = {.node = reference.node, .function = reference.function},
                .value = captured,
                .test_slot = {.value = 2}},
            &body);
    }
    sxml_ir_expression_index closure = {0};
    if (status == SXML_STATUS_OK) {
        status = finish_closure(
            state,
            (closure_body){.function = function,
                           .body = body,
                           .node = reference.node,
                           .local_slot_count = captures_tunnel_value ? 1U : 0U},
            &closure);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state, (sxml_xpath_lowering_block_result){.block = block, .result = closure},
            expression);
    }
    return status;
}

/* Whether a reference to entry of arity leaves out a parameter whose
   default expression reads the focus (XQuery 4.0, 5.18.3): an omitted
   ":= ." or a default function that reads some part of the focus. */
static bool needs_focus_of_reference(const sxml_xpath_lowerer *state,
                                     const sxml_function_entry *entry, size_t arity) {
    if (entry->entry_kind != SXML_FUNCTION_ENTRY_KIND_IR_FUNCTION) {
        return false;
    }
    bool has_expression = false;
    bool reads_focus = false;
    for (size_t parameter_index = arity;
         parameter_index < entry->parameters.function_parameter_count; parameter_index += 1) {
        const sxml_function_parameter *parameter =
            &entry->parameters.function_parameters[parameter_index];
        if (parameter->parameter_default == SXML_PARAMETER_DEFAULT_CONTEXT_VALUE) {
            reads_focus = true;
        } else if (parameter->parameter_default == SXML_PARAMETER_DEFAULT_EXPRESSION) {
            has_expression = true;
            const sxml_ir_focus focus =
                sxml_ir_unit_get_function(
                    state->unit,
                    (sxml_ir_function_index){.value = parameter->default_function_number})
                    ->focus;
            reads_focus = reads_focus || focus.context_value.value != 0 ||
                          focus.context_position.value != 0 || focus.context_size.value != 0;
        }
    }
    return has_expression && reads_focus;
}

/* A reference F#N to a declared function whose omitted defaults read the
   focus (XQuery 4.0, 5.18.3; XPath 4.0, 4.5.4): a closure of arity N that
   captures the parts of the reference's focus those defaults read, and
   whose body calls the full arity with its parameters, the defaults
   computed with the captured focus, which is the closure's own (so a
   default that refers to F#N again is computed only when called). */
typedef struct focused_reference {
    sxml_ast_node_index node;
    sxml_xpath_lowering_block *block;
    sxml_name_identifier name;
    size_t arity;
} focused_reference;

/* The closure's body, lowered in its own function frame. */
typedef struct focused_body_request {
    sxml_ast_node_index node;
    const sxml_function_entry *full;
    size_t arity;
    sxml_ir_function_index closure;
    sxml_ir_focus focus;
} focused_body_request;

static sxml_status lower_focused_body(sxml_xpath_lowerer *state, focused_body_request request,
                                      sxml_ir_expression_index *body) {
    const sxml_ir_function *closure = sxml_ir_unit_get_function(state->unit, request.closure);
    sxml_xpath_lowering_function_frame frame = {
        .function = {.function_index = request.closure,
                     .function_level = state->function->function_level + 1U,
                     .slot_count = closure->slot_count,
                     .captures = NULL,
                     .capture_count = 0},
        .focus = {.kind = SXML_XPATH_LOWERING_FOCUS_KIND_SLOTS, .slots = request.focus},
    };
    sxml_xpath_lowerer_enter_function(state, &frame);
    const size_t full_arity = request.full->parameters.function_parameter_count;
    call_argument *arguments = NULL;
    sxml_status status = sxml_xpath_lowerer_allocate_scratch(
        state,
        (sxml_xpath_lowering_scratch_request){.element_count = full_arity,
                                              .element_size = sizeof(call_argument),
                                              .element_alignment = alignof(call_argument)},
        (void **)&arguments);
    sxml_xpath_lowering_block block = {0};
    for (size_t parameter_index = 0; status == SXML_STATUS_OK && parameter_index < full_arity;
         parameter_index += 1) {
        const sxml_function_parameter *parameter =
            &request.full->parameters.function_parameters[parameter_index];
        arguments[parameter_index] = (call_argument){
            .is_placeholder = false,
            .atom = sxml_ir_slot_atom((sxml_ir_slot){.value = (uint32_t)parameter_index + 1U})};
        if (parameter_index < request.arity) {
            continue;
        }
        if (parameter->parameter_default == SXML_PARAMETER_DEFAULT_EXPRESSION) {
            status = sxml_xpath_lowerer_call_default_function(
                state,
                (sxml_xpath_lowering_default_call){
                    .block = &block,
                    .node = request.node,
                    .default_function_number = parameter->default_function_number},
                &arguments[parameter_index].atom);
        } else {
            /* ":= .", the only other default of a declared function. */
            status = sxml_xpath_lowerer_read_focus(
                state,
                (sxml_xpath_lowering_focus_read){.block = &block,
                                                 .node = request.node,
                                                 .part = SXML_XPATH_LOWERING_FOCUS_PART_VALUE},
                &arguments[parameter_index].atom);
        }
    }
    sxml_ir_expression_index call = {0};
    if (status == SXML_STATUS_OK) {
        const prepared_call prepared = {.node = request.node,
                                        .entry = *request.full,
                                        .arguments = arguments,
                                        .argument_count = full_arity,
                                        .placeholder_count = 0};
        status = emit_call(
            state, (call_emission){.block = &block, .call = &prepared, .coerces_arguments = true},
            &call);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state, (sxml_xpath_lowering_block_result){.block = block, .result = call}, body);
    }
    sxml_xpath_lowerer_release_scratch(state, arguments);
    sxml_xpath_lowerer_leave_function(state, &frame);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_ir_function_replacement replacement = {.index = request.closure, .function = *closure};
    replacement.function.body = *body;
    replacement.function.slot_count = frame.function.slot_count;
    return sxml_ir_unit_replace_function(state->unit, &replacement);
}

static sxml_status lower_focused_reference(sxml_xpath_lowerer *state, focused_reference reference,
                                           sxml_ir_expression_index *expression) {
    sxml_function_entry entry = {0};
    sxml_status status = find_function(
        state, (function_lookup){.function_name = reference.name, .arity = reference.arity},
        &entry);
    const sxml_type_identifier signature = entry.signature;
    sxml_function_entry full = {0};
    if (status == SXML_STATUS_OK) {
        status = find_function(
            state,
            (function_lookup){.function_name = reference.name,
                              .arity = entry.parameters.function_parameter_count},
            &full);
    }
    if (status == SXML_STATUS_OK && full.entry_kind != SXML_FUNCTION_ENTRY_KIND_IR_FUNCTION) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    /* The parts of the focus the omitted defaults read. */
    bool reads_part[3] = {false, false, false};
    for (size_t parameter_index = reference.arity;
         status == SXML_STATUS_OK &&
         parameter_index < full.parameters.function_parameter_count;
         parameter_index += 1) {
        const sxml_function_parameter *parameter =
            &full.parameters.function_parameters[parameter_index];
        if (parameter->parameter_default == SXML_PARAMETER_DEFAULT_EXPRESSION) {
            const sxml_ir_focus focus =
                sxml_ir_unit_get_function(
                    state->unit,
                    (sxml_ir_function_index){.value = parameter->default_function_number})
                    ->focus;
            reads_part[0] = reads_part[0] || focus.context_value.value != 0;
            reads_part[1] = reads_part[1] || focus.context_position.value != 0;
            reads_part[2] = reads_part[2] || focus.context_size.value != 0;
        } else {
            reads_part[0] = true;
        }
    }
    static const sxml_xpath_lowering_focus_part parts[3] = {
        SXML_XPATH_LOWERING_FOCUS_PART_VALUE, SXML_XPATH_LOWERING_FOCUS_PART_POSITION,
        SXML_XPATH_LOWERING_FOCUS_PART_SIZE};
    sxml_ir_atom captured[3] = {{0}};
    uint32_t captured_slots[3] = {0, 0, 0};
    size_t captured_count = 0;
    for (size_t part_index = 0; status == SXML_STATUS_OK && part_index < 3; part_index += 1) {
        if (!reads_part[part_index]) {
            continue;
        }
        status = sxml_xpath_lowerer_read_focus(
            state,
            (sxml_xpath_lowering_focus_read){
                .block = reference.block, .node = reference.node, .part = parts[part_index]},
            &captured[captured_count]);
        captured_count += 1;
        captured_slots[part_index] = (uint32_t)(reference.arity + captured_count);
    }
    sxml_ir_function_index closure = {0};
    if (status == SXML_STATUS_OK) {
        status = add_closure_function(
            state,
            (closure_request){.node = reference.node,
                              .function_name = reference.name,
                              .signature = signature,
                              .parameter_count = (uint32_t)reference.arity,
                              .captured_atoms = {.atoms = captured, .atom_count = captured_count}},
            &closure);
    }
    sxml_ir_expression_index body = {0};
    if (status == SXML_STATUS_OK) {
        status = lower_focused_body(
            state,
            (focused_body_request){
                .node = reference.node,
                .full = &full,
                .arity = reference.arity,
                .closure = closure,
                .focus = {.context_value = {.value = captured_slots[0]},
                          .context_position = {.value = captured_slots[1]},
                          .context_size = {.value = captured_slots[2]}}},
            &body);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = reference.node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_FUNCTION_DEFINITION,
                           .function_definition = {.function = closure}}},
        expression);
}

/* A reference to a context-dependent native row (lower_named_function_
   reference). */
typedef struct native_reference {
    sxml_ast_node_index node;
    sxml_xpath_lowering_block *block;
    sxml_name_identifier name;
    const sxml_function_entry *entry;
} native_reference;

/*
 * A context-dependent function keeps the static context of the reference
 * (XPath 4.0, 4.5.4; F&O 4.0, 1.7), so a library module's
 * fn:static-base-uri#0 or an untrusted module's fn:doc#1 reads its own
 * module when called from another (D275), and a row that takes the
 * caller's focus (fn:function-lookup#2) keeps the reference's focus: a
 * static call of sxml:run-time-closure with the row's function item makes
 * the run-time closure of the reference's place (glossary
 * `run_time_closure`, D287), with the caller's focus when there is one.
 */
static sxml_status lower_native_reference_closure(sxml_xpath_lowerer *state,
                                                  native_reference request,
                                                  sxml_ir_expression_index *expression) {
    sxml_item row_item = {.representation = 0};
    sxml_status status = sxml_function_item_make(
        state->item_heap,
        &(sxml_function_item_request){
            .function_name = request.name,
            .signature = request.entry->signature,
            .function_annotations = {.function_annotations = NULL,
                                     .function_annotation_count = 0},
            .captured_values = {.sequences = NULL, .sequence_count = 0},
            .body = {.state = (void *)request.entry->native_function,
                     .operations = &sxml_native_function_body_operations}},
        &row_item);
    sxml_ir_atom atoms[4] = {{0}};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_item_constant(state, row_item, &atoms[0]);
    }
    const bool passes_focus =
        (request.entry->native_function->properties &
         SXML_NATIVE_FUNCTION_TAKES_CALLER_FOCUS) != 0 &&
        state->function->focus->kind != SXML_XPATH_LOWERING_FOCUS_KIND_ABSENT;
    static const sxml_xpath_lowering_focus_part focus_parts[3] = {
        SXML_XPATH_LOWERING_FOCUS_PART_VALUE, SXML_XPATH_LOWERING_FOCUS_PART_POSITION,
        SXML_XPATH_LOWERING_FOCUS_PART_SIZE};
    for (size_t part_index = 0; passes_focus && status == SXML_STATUS_OK && part_index < 3;
         part_index += 1) {
        status = sxml_xpath_lowerer_read_focus(
            state,
            (sxml_xpath_lowering_focus_read){
                .block = request.block, .node = request.node, .part = focus_parts[part_index]},
            &atoms[1 + part_index]);
    }
    sxml_ir_atom_list arguments = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_atoms(
            state->unit,
            (sxml_ir_atom_view){.atoms = atoms, .atom_count = passes_focus ? 4U : 1U},
            &arguments);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = request.node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_STATIC_CALL,
                           .static_call = {.target = {.target_kind =
                                                          SXML_IR_FUNCTION_TARGET_KIND_NATIVE,
                                                      .native_function =
                                                          &sxml_evaluator_run_time_closure_function},
                                           .arguments = arguments,
                                           .module_number =
                                               state->static_context->ir_module_number}}},
        expression);
}

/* A named function reference (XPath 4.0, section 4.5.4). */
static sxml_status
lower_named_function_reference(sxml_xpath_lowerer *state,
                               sxml_xpath_lowering_node_in_block request,
                               sxml_ir_expression_index *expression) {
    const sxml_ast_node_index node = request.node;
    sxml_name_identifier name = {0};
    sxml_status status = resolve_function_name(
        state, child_of(state, node, SXML_AST_FIELD_NAME), &name);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_byte_view arity_text =
        text_of(state, child_of(state, node, SXML_AST_FIELD_ARITY));
    uint64_t arity = 0;
    for (size_t digit_index = 0; digit_index < arity_text.byte_count;
         digit_index += 1) {
        arity = arity * 10U + (uint64_t)(arity_text.bytes[digit_index] - '0');
        if (arity > UINT32_MAX) {
            break;
        }
    }
    const context_function *context =
        arity == 0 ? find_context_function(state, child_of(state, node, SXML_AST_FIELD_NAME))
                   : NULL;
    if (context != NULL) {
        return lower_context_function_reference(
            state, (context_reference){.node = node, .function = context, .name = name},
            expression);
    }
    if (arity == 0 && is_current_output_uri(state, child_of(state, node, SXML_AST_FIELD_NAME))) {
        return lower_output_uri_reference(state, (output_uri_reference){.node = node, .name = name},
                                          expression);
    }
    sxml_function_entry entry = {0};
    if (arity <= UINT32_MAX) {
        status = find_function(
            state,
            (function_lookup){.function_name = name, .arity = (size_t)arity},
            &entry);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if (entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE) {
        return sxml_xpath_lowerer_report_static_error(
            state, node,
            SXML_BYTE_VIEW_FROM_LITERAL(
                "XPST0017 no function with this name and arity is known"));
    }
    /* Without a focus (a function body), the reference is the IR function
       of the shorter arity, whose defaults raise XPDY0002 when called. */
    if (state->function->focus->kind != SXML_XPATH_LOWERING_FOCUS_KIND_ABSENT &&
        needs_focus_of_reference(state, &entry, (size_t)arity)) {
        return lower_focused_reference(
            state,
            (focused_reference){.node = node, .block = request.block, .name = name,
                                .arity = (size_t)arity},
            expression);
    }
    const uint32_t properties = native_properties(&entry);
    const bool reads_position_or_size =
        (properties & (SXML_NATIVE_FUNCTION_READS_CONTEXT_POSITION |
                       SXML_NATIVE_FUNCTION_READS_CONTEXT_SIZE)) != 0;
    const bool omits_current_item =
        arity < entry.parameters.function_parameter_count &&
        entry.parameters.function_parameters[arity].parameter_default ==
            SXML_PARAMETER_DEFAULT_CURRENT_ITEM;
    /* A reference to fn:current#0 captures nothing: called, it has no
       current item (XTDE1360, raised by the row). */
    /* regex-group#1 keeps the current captured groups (XSLT 4.0, 17.2.2):
       a context variable is captured as a context value is. */
    const bool omits_context_variable =
        arity < entry.parameters.function_parameter_count &&
        entry.parameters.function_parameters[arity].parameter_default ==
            SXML_PARAMETER_DEFAULT_CONTEXT_VARIABLE;
    const bool omits_context_value =
        !omits_current_item &&
        arity < entry.parameters.function_parameter_count &&
        (entry.parameters.function_parameters[arity].parameter_default ==
             SXML_PARAMETER_DEFAULT_CONTEXT_VALUE ||
         omits_context_variable);
    if (entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_FUNCTION_ITEM) {
        /* The bound item itself (D196). */
        sxml_item_retain(entry.function_item);
        sxml_ir_atom function_item = {0};
        status = sxml_xpath_lowerer_add_item_constant(state, entry.function_item, &function_item);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_ATOM,
                               .atom = function_item}},
            expression);
    }
    if (!reads_position_or_size && !omits_context_value &&
        (properties & SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT) != 0) {
        /* A context-dependent function keeps the static context of the
           reference (XPath 4.0, 4.5.4; F&O 4.0, 1.7): a closure of this
           module calls the row, so a library module's fn:static-base-uri#0
           or an untrusted module's fn:doc#1 reads its own module when
           called from another (D275). */
        return lower_native_reference_closure(
            state,
            (native_reference){.node = node, .block = request.block, .name = name,
                               .entry = &entry},
            expression);
    }
    if (!reads_position_or_size && !omits_context_value) {
        return sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_FUNCTION_REFERENCE,
                    .function_reference = {.target = target_of(&entry),
                                           .arity = (uint32_t)arity,
                                           .signature = entry.signature}}},
            expression);
    }
    /* A focus-dependent reference captures the focus when it is made
       (XPath 4.0, section 4.5.4): a closure of the same arity. */
    sxml_ir_atom captured = {0};
    sxml_function_entry call_entry = entry;
    if (reads_position_or_size) {
        status = sxml_xpath_lowerer_read_focus(
            state,
            (sxml_xpath_lowering_focus_read){
                .block = request.block,
                .node = node,
                .part = (properties & SXML_NATIVE_FUNCTION_READS_CONTEXT_POSITION) != 0
                            ? SXML_XPATH_LOWERING_FOCUS_PART_POSITION
                            : SXML_XPATH_LOWERING_FOCUS_PART_SIZE},
            &captured);
    } else {
        /* The closure calls the next arity with its parameters and the
           captured context value (or the entry itself when it takes that
           parameter, D149). */
        if (entry.parameter_types.sequence_type_count <= (size_t)arity) {
            status = find_function(
                state,
                (function_lookup){.function_name = name,
                                  .arity = (size_t)arity + 1U},
                &call_entry);
        }
        if (status == SXML_STATUS_OK &&
            call_entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE) {
            /* The table lists a context-value default it does not serve. */
            status = SXML_STATUS_INVALID_ARGUMENT;
        }
        sxml_ir_atom value = {0};
        if (status == SXML_STATUS_OK && omits_context_variable) {
            status = read_context_variable(
                state,
                (context_variable_read){
                    .parameter_name =
                        entry.parameters.function_parameters[arity].parameter_name,
                    .block = request.block,
                    .node = node},
                &value);
        } else if (status == SXML_STATUS_OK) {
            status = read_context_default(
                state,
                (context_default){.block = request.block,
                                  .node = node,
                                  .parameter = &entry.parameters.function_parameters[arity]},
                &value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_coerce_atom(
                state,
                (sxml_xpath_lowering_coercion_request){
                    .block = request.block,
                    .node = node,
                    .value = value,
                    .sequence_type = parameter_type_of(&call_entry, (size_t)arity),
                    .role = SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT},
                &captured);
        }
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_ir_function_index function = {0};
    status = add_closure_function(
        state,
        (closure_request){.node = node,
                          .function_name = name,
                          .signature = entry.signature,
                          .parameter_count = (uint32_t)arity,
                          .captured_atoms = {.atoms = &captured,
                                             .atom_count = 1}},
        &function);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (reads_position_or_size) {
        return finish_closure(
            state,
            (closure_body){
                .function = function,
                .body = {.expression_kind = SXML_IR_EXPRESSION_KIND_ATOM,
                         .atom = sxml_ir_slot_atom((sxml_ir_slot){.value = 1})},
                .node = node},
            expression);
    }
    if (call_entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_CONSTRUCTOR) {
        /* xs:T#0: a cast of the captured context value (XPath 4.0,
           section 4.5.1.3). */
        sxml_ir_cast cast = {
            .value = sxml_ir_slot_atom((sxml_ir_slot){.value = (uint32_t)arity + 1U}),
            .target_type = call_entry.constructor_type,
            .allows_empty = true};
        status = add_cast_namespaces(state, &cast);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return finish_closure(
            state,
            (closure_body){.function = function,
                           .body = {.expression_kind = SXML_IR_EXPRESSION_KIND_CAST,
                                    .cast = cast},
                           .node = node},
            expression);
    }
    void *memory = NULL;
    status = sxml_xpath_lowerer_allocate_scratch(
        state,
        (sxml_xpath_lowering_scratch_request){.element_count = (size_t)arity + 1U,
                          .element_size = sizeof(sxml_ir_atom),
                          .element_alignment = alignof(sxml_ir_atom)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_ir_atom *atoms = memory;
    for (uint32_t parameter_number = 1; parameter_number <= arity + 1U;
         parameter_number += 1) {
        atoms[parameter_number - 1] =
            sxml_ir_slot_atom((sxml_ir_slot){.value = parameter_number});
    }
    sxml_ir_atom_list arguments = {0};
    status = sxml_ir_unit_add_atoms(
        state->unit,
        (sxml_ir_atom_view){.atoms = atoms, .atom_count = (size_t)arity + 1U},
        &arguments);
    sxml_xpath_lowerer_release_scratch(state, memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return finish_closure(
        state,
        (closure_body){
            .function = function,
            .body = {.expression_kind = SXML_IR_EXPRESSION_KIND_STATIC_CALL,
                     .static_call = {.target = target_of(&call_entry),
                                     .arguments = arguments}},
            .node = node},
        expression);
}

/* --------------------------------------------------------------- Paths */

static bool is_reverse_axis(sxml_axis axis) {
    switch (axis) {
    case SXML_AXIS_PARENT:
    case SXML_AXIS_ANCESTOR:
    case SXML_AXIS_ANCESTOR_OR_SELF:
    case SXML_AXIS_PRECEDING_SIBLING:
    case SXML_AXIS_PRECEDING_SIBLING_OR_SELF:
    case SXML_AXIS_PRECEDING:
    case SXML_AXIS_PRECEDING_OR_SELF:
        return true;
    case SXML_AXIS_SELF:
    case SXML_AXIS_CHILD:
    case SXML_AXIS_DESCENDANT:
    case SXML_AXIS_DESCENDANT_OR_SELF:
    case SXML_AXIS_ATTRIBUTE:
    case SXML_AXIS_NAMESPACE:
    case SXML_AXIS_FOLLOWING_SIBLING:
    case SXML_AXIS_FOLLOWING_SIBLING_OR_SELF:
    case SXML_AXIS_FOLLOWING:
    case SXML_AXIS_FOLLOWING_OR_SELF:
        return false;
    }
    return false;
}

/* The sxml_axis of an axis written in a step. */
static bool axis_of(sxml_ast_axis written, sxml_axis *axis) {
    switch (written) {
    case SXML_AST_AXIS_ANCESTOR:
        *axis = SXML_AXIS_ANCESTOR;
        return true;
    case SXML_AST_AXIS_ANCESTOR_OR_SELF:
        *axis = SXML_AXIS_ANCESTOR_OR_SELF;
        return true;
    case SXML_AST_AXIS_ATTRIBUTE:
        *axis = SXML_AXIS_ATTRIBUTE;
        return true;
    case SXML_AST_AXIS_CHILD:
        *axis = SXML_AXIS_CHILD;
        return true;
    case SXML_AST_AXIS_DESCENDANT:
        *axis = SXML_AXIS_DESCENDANT;
        return true;
    case SXML_AST_AXIS_DESCENDANT_OR_SELF:
        *axis = SXML_AXIS_DESCENDANT_OR_SELF;
        return true;
    case SXML_AST_AXIS_FOLLOWING:
        *axis = SXML_AXIS_FOLLOWING;
        return true;
    case SXML_AST_AXIS_FOLLOWING_OR_SELF:
        *axis = SXML_AXIS_FOLLOWING_OR_SELF;
        return true;
    case SXML_AST_AXIS_FOLLOWING_SIBLING:
        *axis = SXML_AXIS_FOLLOWING_SIBLING;
        return true;
    case SXML_AST_AXIS_FOLLOWING_SIBLING_OR_SELF:
        *axis = SXML_AXIS_FOLLOWING_SIBLING_OR_SELF;
        return true;
    case SXML_AST_AXIS_NAMESPACE:
        *axis = SXML_AXIS_NAMESPACE;
        return true;
    case SXML_AST_AXIS_PARENT:
        *axis = SXML_AXIS_PARENT;
        return true;
    case SXML_AST_AXIS_PRECEDING:
        *axis = SXML_AXIS_PRECEDING;
        return true;
    case SXML_AST_AXIS_PRECEDING_OR_SELF:
        *axis = SXML_AXIS_PRECEDING_OR_SELF;
        return true;
    case SXML_AST_AXIS_PRECEDING_SIBLING:
        *axis = SXML_AXIS_PRECEDING_SIBLING;
        return true;
    case SXML_AST_AXIS_PRECEDING_SIBLING_OR_SELF:
        *axis = SXML_AXIS_PRECEDING_SIBLING_OR_SELF;
        return true;
    case SXML_AST_AXIS_SELF:
        *axis = SXML_AXIS_SELF;
        return true;
    case SXML_AST_AXIS_NONE:
    case SXML_AST_AXIS_ITEM:
        break;
    }
    return false;
}

/* The node test of a step as a registered item type (src/ir_internal.h,
   STEP): a name test or wildcard gets the principal node kind of the axis
   (XPath 4.0, section 4.6.5.1). */
typedef struct node_test_request {
    sxml_ast_node_index test;
    sxml_axis axis;
} node_test_request;

/* A node test that is not a union of node tests. */
static sxml_status resolve_simple_node_test(sxml_xpath_lowerer *state,
                                            node_test_request request,
                                            sxml_type_identifier *node_test) {
    const sxml_ast_node *test = node_of(state, request.test);
    switch ((uint32_t)test->kind) {
    case SXML_AST_KIND_NONE:
        *node_test = sxml_builtin_type_identifier(SXML_TYPE_GENERIC_NODE);
        return SXML_STATUS_OK;
    case SXML_AST_KIND_NCNAME:
    case SXML_AST_KIND_PREFIXED_NAME:
    case SXML_AST_KIND_URI_QUALIFIED_NAME:
    case SXML_AST_KIND_WILDCARD:
        break;
    case SXML_AST_KIND_DYNAMIC_NODE_TEST:
        /* Lowered by the axis step (begin_axis_step); never inside a
           union of node tests (UnionNodeTest has simple ones only). */
        return SXML_STATUS_INVALID_ARGUMENT;
    default:
        return sxml_xpath_lowerer_resolve_item_type(state, request.test, node_test);
    }
    sxml_node_kind principal_kind = SXML_NODE_KIND_ELEMENT;
    sxml_xpath_name_role name_role = SXML_XPATH_NAME_ROLE_ELEMENT_OR_TYPE;
    if (request.axis == SXML_AXIS_ATTRIBUTE) {
        principal_kind = SXML_NODE_KIND_ATTRIBUTE;
        name_role = SXML_XPATH_NAME_ROLE_NO_NAMESPACE;
    } else if (request.axis == SXML_AXIS_NAMESPACE) {
        principal_kind = SXML_NODE_KIND_NAMESPACE;
        name_role = SXML_XPATH_NAME_ROLE_NO_NAMESPACE;
    }
    /* A name test on the namespace axis names the prefix, a name in no
       namespace (D77); a prefixed name there matches nothing. */
    sxml_name_test name_test = {.name_test_kind = SXML_NAME_TEST_KIND_ANY_NAME};
    if (test->kind == SXML_AST_KIND_WILDCARD) {
        switch (test->detail.name_test_kind) {
        case SXML_NAME_TEST_KIND_ANY_NAME:
            break;
        case SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD:
            name_test = (sxml_name_test){
                .name_test_kind = SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD,
                .local_name =
                    sxml_ast_get_text(state->ast, test->payload.name.local_name)};
            break;
        case SXML_NAME_TEST_KIND_NAMESPACE_WILDCARD:
        case SXML_NAME_TEST_KIND_EXPANDED_NAME: {
            sxml_xpath_resolved_name resolved = {0};
            sxml_status status = sxml_xpath_resolve_name(
                &(sxml_xpath_name_request){
                    .ast = state->ast,
                    .name_node = request.test,
                    .name_role = name_role,
                    .static_context = state->static_context,
                    .error_record = state->error_record},
                &resolved);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            name_test = (sxml_name_test){
                .name_test_kind = SXML_NAME_TEST_KIND_NAMESPACE_WILDCARD,
                .namespace_uri = resolved.namespace_uri};
            break;
        }
        }
    } else {
        sxml_xpath_resolved_name resolved = {0};
        sxml_status status = sxml_xpath_resolve_name(
            &(sxml_xpath_name_request){.ast = state->ast,
                                       .name_node = request.test,
                                       .name_role = name_role,
                                       .static_context = state->static_context,
                                       .error_record = state->error_record},
            &resolved);
        sxml_name_identifier name = {0};
        if (status == SXML_STATUS_OK && resolved.is_any_namespace &&
            test->kind == SXML_AST_KIND_NCNAME) {
            /* "##any": the element name matching rule reads local as
               *:local (XPath 4.0, 2.2.1). */
            name_test = (sxml_name_test){
                .name_test_kind = SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD,
                .local_name = resolved.local_name};
        } else {
            if (status == SXML_STATUS_OK) {
                status = sxml_name_pool_intern_name(
                    state->name_pool,
                    &(sxml_name_request){.namespace_uri = resolved.namespace_uri,
                                         .local_name = resolved.local_name},
                    &name);
            }
            if (status != SXML_STATUS_OK) {
                return status;
            }
            name_test = (sxml_name_test){
                .name_test_kind = SXML_NAME_TEST_KIND_EXPANDED_NAME,
                .expanded_name = name};
        }
    }
    return sxml_type_registry_register_item_type(
        state->type_registry,
        &(sxml_type_description){
            .variety = SXML_TYPE_VARIETY_NODE_TEST,
            .variety_details = {.node_test = {.node_kind = principal_kind,
                                              .name_test = name_test}}},
        node_test);
}

/* A node test; a union of node tests (XPath 4.0, 4.6.5.1) is a choice of
   its members, which are simple node tests (UnionNodeTest). */
static sxml_status resolve_node_test(sxml_xpath_lowerer *state, node_test_request request,
                                     sxml_type_identifier *node_test) {
    if (node_of(state, request.test)->kind != SXML_AST_KIND_UNION_NODE_TEST) {
        return resolve_simple_node_test(state, request, node_test);
    }
    size_t member_count = 0;
    for (sxml_ast_node_index member =
             child_of(state, request.test, SXML_AST_FIELD_TEST);
         member.value != 0; member = next_of(state, member)) {
        member_count += 1;
    }
    void *memory = NULL;
    sxml_status status = sxml_xpath_lowerer_allocate_scratch(
        state,
        (sxml_xpath_lowering_scratch_request){.element_count = member_count,
                          .element_size = sizeof(sxml_type_identifier),
                          .element_alignment = alignof(sxml_type_identifier)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_type_identifier *members = memory;
    size_t member_index = 0;
    for (sxml_ast_node_index member =
             child_of(state, request.test, SXML_AST_FIELD_TEST);
         status == SXML_STATUS_OK && member.value != 0;
         member = next_of(state, member)) {
        status = resolve_simple_node_test(
            state, (node_test_request){.test = member, .axis = request.axis},
            &members[member_index]);
        member_index += 1;
    }
    if (status == SXML_STATUS_OK) {
        status = member_count == 1
                     ? SXML_STATUS_OK
                     : sxml_type_registry_register_item_type(
                           state->type_registry,
                           &(sxml_type_description){
                               .variety = SXML_TYPE_VARIETY_CHOICE,
                               .variety_details = {
                                   .member_types = {
                                       .type_identifiers = members,
                                       .type_identifier_count = member_count}}},
                           node_test);
        if (member_count == 1) {
            *node_test = members[0];
        }
    }
    sxml_xpath_lowerer_release_scratch(state, memory);
    return status;
}

sxml_status sxml_xpath_lowerer_resolve_step_test(sxml_xpath_lowerer *lowerer,
                                                 const sxml_xpath_step_test_request *request,
                                                 sxml_type_identifier *node_test) {
    const sxml_ast *ast = lowerer->ast;
    const sxml_xpath_static_context *static_context = lowerer->static_context;
    lowerer->ast = request->ast;
    lowerer->static_context = request->static_context;
    const sxml_status status = resolve_node_test(
        lowerer, (node_test_request){.test = request->test, .axis = request->axis}, node_test);
    lowerer->ast = ast;
    lowerer->static_context = static_context;
    return status;
}

/* A STEP from origin, bound in block. */
typedef struct step_request {
    sxml_xpath_lowering_block *block;
    sxml_ast_node_index node;
    sxml_ir_atom origin;
    sxml_axis axis;
    sxml_type_identifier node_test;
    /* sxml_ir_step.has_qualified_name_test and is_xnode_type_test. */
    bool has_qualified_name_test;
    bool is_xnode_type_test;
} step_request;

static sxml_status add_step(sxml_xpath_lowerer *state, step_request request,
                            sxml_ir_expression_index *expression) {
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = request.node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_STEP,
                           .step = {.origin = request.origin,
                                    .axis = request.axis,
                                    .node_test = request.node_test,
                                    .has_qualified_name_test =
                                        request.has_qualified_name_test,
                                    .is_xnode_type_test = request.is_xnode_type_test}}},
        expression);
}

static sxml_status add_document_order(sxml_xpath_lowerer *state, atom_at request,
                                      sxml_ir_expression_index *expression) {
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = request.node,
            .expression = {
                .expression_kind = SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER,
                .document_order = {.input = request.atom}}},
        expression);
}

/* "E1//" : E1/descendant-or-self::node(), a MAP of one step (XPath 4.0,
   section 4.6.3), in document order and bound. */
typedef struct descendant_request {
    sxml_xpath_lowering_block *block;
    sxml_ast_node_index node;
    sxml_ir_atom input;
} descendant_request;

static sxml_status add_descendants(sxml_xpath_lowerer *state, descendant_request request,
                                   sxml_ir_atom *atom) {
    sxml_ir_slot item = {0};
    sxml_status status = sxml_xpath_lowerer_add_slot(state, &item);
    sxml_ir_expression_index step = {0};
    if (status == SXML_STATUS_OK) {
        status = add_step(
            state,
            (step_request){
                .block = request.block,
                .node = request.node,
                .origin = sxml_ir_slot_atom(item),
                .axis = SXML_AXIS_DESCENDANT_OR_SELF,
                .node_test = sxml_builtin_type_identifier(SXML_TYPE_GENERIC_NODE)},
            &step);
    }
    sxml_ir_expression_index map = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = request.node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_MAP,
                               .map = {.input = request.input,
                                       .focus = {.context_value = item},
                                       .body = step,
                                       .flags = SXML_IR_MAP_REQUIRES_NODES}}},
            &map);
    }
    sxml_ir_atom mapped = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = request.block,
                                                      .expression = map},
            &mapped);
    }
    sxml_ir_expression_index ordered = {0};
    if (status == SXML_STATUS_OK) {
        status = add_document_order(
            state, (atom_at){.node = request.node, .atom = mapped}, &ordered);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_bind_expression(
        state,
        (sxml_xpath_lowering_expression_in_block){.block = request.block,
                                                  .expression = ordered},
        atom);
}

/* ------------------------------------------------------------- Chains */

/* The field of a chain node's left operand, NONE for other kinds. */
static sxml_ast_field chain_field(sxml_ast_kind kind) {
    switch ((uint32_t)kind) {
    case SXML_AST_KIND_OR_EXPRESSION:
    case SXML_AST_KIND_AND_EXPRESSION:
    case SXML_AST_KIND_COMPARISON_EXPRESSION:
    case SXML_AST_KIND_OTHERWISE_EXPRESSION:
    case SXML_AST_KIND_STRING_CONCATENATION_EXPRESSION:
    case SXML_AST_KIND_RANGE_EXPRESSION:
    case SXML_AST_KIND_ADDITIVE_EXPRESSION:
    case SXML_AST_KIND_MULTIPLICATIVE_EXPRESSION:
    case SXML_AST_KIND_UNION_EXPRESSION:
    case SXML_AST_KIND_INTERSECT_EXCEPT_EXPRESSION:
    case SXML_AST_KIND_PIPELINE_EXPRESSION:
    case SXML_AST_KIND_SIMPLE_MAP_EXPRESSION:
    case SXML_AST_KIND_RELATIVE_PATH_EXPRESSION:
    case SXML_AST_KIND_BUT_WITH_EXPRESSION:
        return SXML_AST_FIELD_LEFT;
    case SXML_AST_KIND_FILTER_EXPRESSION:
    case SXML_AST_KIND_LOOKUP_EXPRESSION:
    case SXML_AST_KIND_ARROW_EXPRESSION:
    case SXML_AST_KIND_METHOD_CALL:
        return SXML_AST_FIELD_VALUE;
    case SXML_AST_KIND_DYNAMIC_FUNCTION_CALL:
        return SXML_AST_FIELD_FUNCTION;
    default:
        return SXML_AST_FIELD_NONE;
    }
}

static bool binary_operator_of(sxml_ast_operator written,
                               sxml_ir_binary_operator *operator) {
    switch (written) {
    case SXML_AST_OPERATOR_VALUE_EQUAL:
        *operator = SXML_IR_BINARY_OPERATOR_VALUE_EQUAL;
        return true;
    case SXML_AST_OPERATOR_VALUE_NOT_EQUAL:
        *operator = SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL;
        return true;
    case SXML_AST_OPERATOR_VALUE_LESS:
        *operator = SXML_IR_BINARY_OPERATOR_VALUE_LESS;
        return true;
    case SXML_AST_OPERATOR_VALUE_LESS_OR_EQUAL:
        *operator = SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL;
        return true;
    case SXML_AST_OPERATOR_VALUE_GREATER:
        *operator = SXML_IR_BINARY_OPERATOR_VALUE_GREATER;
        return true;
    case SXML_AST_OPERATOR_VALUE_GREATER_OR_EQUAL:
        *operator = SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL;
        return true;
    case SXML_AST_OPERATOR_GENERAL_EQUAL:
        *operator = SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL;
        return true;
    case SXML_AST_OPERATOR_GENERAL_NOT_EQUAL:
        *operator = SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL;
        return true;
    case SXML_AST_OPERATOR_GENERAL_LESS:
        *operator = SXML_IR_BINARY_OPERATOR_GENERAL_LESS;
        return true;
    case SXML_AST_OPERATOR_GENERAL_LESS_OR_EQUAL:
        *operator = SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL;
        return true;
    case SXML_AST_OPERATOR_GENERAL_GREATER:
        *operator = SXML_IR_BINARY_OPERATOR_GENERAL_GREATER;
        return true;
    case SXML_AST_OPERATOR_GENERAL_GREATER_OR_EQUAL:
        *operator = SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL;
        return true;
    case SXML_AST_OPERATOR_IS:
        *operator = SXML_IR_BINARY_OPERATOR_IS;
        return true;
    case SXML_AST_OPERATOR_IS_NOT:
        *operator = SXML_IR_BINARY_OPERATOR_IS_NOT;
        return true;
    case SXML_AST_OPERATOR_PRECEDES:
        *operator = SXML_IR_BINARY_OPERATOR_PRECEDES;
        return true;
    case SXML_AST_OPERATOR_FOLLOWS:
        *operator = SXML_IR_BINARY_OPERATOR_FOLLOWS;
        return true;
    case SXML_AST_OPERATOR_PRECEDES_OR_IS:
        *operator = SXML_IR_BINARY_OPERATOR_PRECEDES_OR_IS;
        return true;
    case SXML_AST_OPERATOR_FOLLOWS_OR_IS:
        *operator = SXML_IR_BINARY_OPERATOR_FOLLOWS_OR_IS;
        return true;
    case SXML_AST_OPERATOR_CONCATENATE:
        *operator = SXML_IR_BINARY_OPERATOR_CONCATENATE;
        return true;
    case SXML_AST_OPERATOR_TO:
        *operator = SXML_IR_BINARY_OPERATOR_RANGE;
        return true;
    case SXML_AST_OPERATOR_PLUS:
        *operator = SXML_IR_BINARY_OPERATOR_ADD;
        return true;
    case SXML_AST_OPERATOR_MINUS:
        *operator = SXML_IR_BINARY_OPERATOR_SUBTRACT;
        return true;
    case SXML_AST_OPERATOR_MULTIPLY:
        *operator = SXML_IR_BINARY_OPERATOR_MULTIPLY;
        return true;
    case SXML_AST_OPERATOR_DIVIDE:
        *operator = SXML_IR_BINARY_OPERATOR_DIVIDE;
        return true;
    case SXML_AST_OPERATOR_INTEGER_DIVIDE:
        *operator = SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE;
        return true;
    case SXML_AST_OPERATOR_MODULO:
        *operator = SXML_IR_BINARY_OPERATOR_MODULO;
        return true;
    case SXML_AST_OPERATOR_UNION:
        *operator = SXML_IR_BINARY_OPERATOR_UNION;
        return true;
    case SXML_AST_OPERATOR_INTERSECT:
        *operator = SXML_IR_BINARY_OPERATOR_INTERSECT;
        return true;
    case SXML_AST_OPERATOR_EXCEPT:
        *operator = SXML_IR_BINARY_OPERATOR_EXCEPT;
        return true;
    case SXML_AST_OPERATOR_NONE:
    case SXML_AST_OPERATOR_OR:
    case SXML_AST_OPERATOR_AND:
    case SXML_AST_OPERATOR_OTHERWISE:
    case SXML_AST_OPERATOR_SIMPLE_MAP:
    case SXML_AST_OPERATOR_SLASH:
    case SXML_AST_OPERATOR_DOUBLE_SLASH:
    case SXML_AST_OPERATOR_PIPELINE:
    case SXML_AST_OPERATOR_SEQUENCE_ARROW:
    case SXML_AST_OPERATOR_MAPPING_ARROW:
    case SXML_AST_OPERATOR_SOME:
    case SXML_AST_OPERATOR_EVERY:
        break;
    }
    return false;
}

/* A CONDITIONAL on condition with two branches already lowered. */
typedef struct conditional_request {
    sxml_ast_node_index node;
    sxml_ir_atom condition;
    sxml_ir_expression_index then_branch;
    sxml_ir_expression_index else_branch;
} conditional_request;

static sxml_status add_conditional(sxml_xpath_lowerer *state, conditional_request request,
                                   sxml_ir_expression_index *expression) {
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = request.node,
            .expression = {
                .expression_kind = SXML_IR_EXPRESSION_KIND_CONDITIONAL,
                .conditional = {.condition = request.condition,
                                .then_branch = request.then_branch,
                                .else_branch = request.else_branch}}},
        expression);
}

/* A shared constant as an ATOM expression at node. */
typedef struct shared_constant_at {
    sxml_ast_node_index node;
    shared_constant which;
} shared_constant_at;

static sxml_status add_shared_constant_expression(
    sxml_xpath_lowerer *state, shared_constant_at request,
    sxml_ir_expression_index *expression) {
    const sxml_ast_node_index node = request.node;
    const shared_constant which = request.which;
    sxml_ir_atom atom = {0};
    sxml_status status = get_shared_constant(state, which, &atom);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return add_atom_expression(state, (atom_at){.node = node, .atom = atom},
                               expression);
}

/* Lowers the bindings of a FLWOR or quantified expression from binding
   (whose clause is clause, for FLWOR) on, then result. */
typedef struct binding_cursor {
    sxml_ast_node_index clause;
    sxml_ast_node_index binding;
} binding_cursor;

/* The binding after cursor, moving to the next clause of a FLWOR. */
static binding_cursor next_binding(const sxml_xpath_lowerer *state,
                                   binding_cursor cursor) {
    sxml_ast_node_index binding = next_of(state, cursor.binding);
    sxml_ast_node_index clause = cursor.clause;
    while (binding.value == 0 && clause.value != 0) {
        clause = next_of(state, clause);
        binding = child_of(state, clause, SXML_AST_FIELD_BINDING);
    }
    return (binding_cursor){.clause = clause, .binding = binding};
}

sxml_status sxml_xpath_lowerer_push_typed_variable(
    sxml_xpath_lowerer *state, sxml_xpath_lowering_typed_variable request) {
    sxml_name_identifier name = {0};
    sxml_status status = sxml_xpath_lowerer_resolve_variable_name(
        state, child_of(state, request.variable, SXML_AST_FIELD_NAME), &name);
    sxml_sequence_type declared_type = {.item_type = {0}, .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    if (status == SXML_STATUS_OK) {
        status = resolve_declared_type(
            state, child_of(state, request.variable, SXML_AST_FIELD_TYPE),
            &declared_type);
    }
    sxml_ir_atom value = request.value;
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_coerce_atom(state,
                             (sxml_xpath_lowering_coercion_request){
                                 .block = request.block,
                                 .node = request.variable,
                                 .value = request.value,
                                 .sequence_type = declared_type,
                                 .role = SXML_IR_COERCION_ROLE_VARIABLE},
                             &value);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_push_variable(
        state, (sxml_xpath_lowering_scope_entry){.variable_name = name,
                             .function_level = state->function->function_level,
                             .atom = value});
}

/* True when every alternative of a choice is a generalized atomic type
   (XPath 4.0, section 3.2.3), the only choices a cast targets. */
static sxml_status choice_is_generalized_atomic(const sxml_xpath_lowerer *state,
                                                const sxml_type_description *choice,
                                                sxml_emptiness *is_atomic) {
    bool *atomic = &is_atomic->is_empty;
    const sxml_type_identifier_view members = choice->variety_details.member_types;
    *atomic = true;
    for (size_t member_index = 0; *atomic && member_index < members.type_identifier_count;
         member_index += 1) {
        sxml_type_description member;
        const sxml_status status = sxml_type_registry_describe_type(
            state->type_registry, members.type_identifiers[member_index], &member);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        *atomic = member.variety == SXML_TYPE_VARIETY_ATOMIC ||
                  member.variety == SXML_TYPE_VARIETY_UNION ||
                  member.variety == SXML_TYPE_VARIETY_ENUMERATION;
    }
    return SXML_STATUS_OK;
}

/* A cast target (XPath 4.0, section 4.19.2): a generalized atomic, list
   or union type, an array, map or record type (a composite cast), or the
   name of one; XPST0080 for the abstract types and other item types,
   XPST0051 (XQuery: XQST0052) for a name that is not a simple type. */
static sxml_status resolve_cast_target(sxml_xpath_lowerer *state,
                                       sxml_ast_node_index target,
                                       sxml_type_identifier *target_type) {
    const sxml_ast_node_index type_node =
        child_of(state, target, SXML_AST_FIELD_TYPE);
    const sxml_ast_kind kind = node_of(state, type_node)->kind;
    if (kind != SXML_AST_KIND_NCNAME && kind != SXML_AST_KIND_PREFIXED_NAME &&
        kind != SXML_AST_KIND_URI_QUALIFIED_NAME) {
        sxml_type_identifier item_type = {0};
        sxml_type_description description = {0};
        sxml_status status =
            sxml_xpath_lowerer_resolve_item_type(state, type_node, &item_type);
        if (status == SXML_STATUS_OK) {
            status = sxml_type_registry_describe_type(state->type_registry, item_type,
                                                      &description);
        }
        sxml_emptiness is_atomic = {.is_empty = true};
        if (status == SXML_STATUS_OK && description.variety == SXML_TYPE_VARIETY_CHOICE) {
            status = choice_is_generalized_atomic(state, &description, &is_atomic);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!is_atomic.is_empty) {
            return sxml_xpath_lowerer_report_static_error(
                state, type_node,
                SXML_BYTE_VIEW_FROM_LITERAL("XPST0080 a choice cast target must be a "
                                            "generalized atomic type"));
        }
        *target_type = item_type;
        return SXML_STATUS_OK;
    }
    sxml_xpath_resolved_name resolved = {0};
    sxml_status status = sxml_xpath_resolve_name(
        &(sxml_xpath_name_request){
            .ast = state->ast,
            .name_node = type_node,
            .name_role = SXML_XPATH_NAME_ROLE_ELEMENT_OR_TYPE,
            .static_context = state->static_context,
            .error_record = state->error_record},
        &resolved);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (resolved.is_any_namespace) {
        /* "##any": a type name is in xs (XPath 4.0, 2.2.1). */
        resolved.namespace_uri = sxml_well_known_namespace_identifier(SXML_NAMESPACE_XML_SCHEMA);
    }
    sxml_name_identifier name = {0};
    sxml_type_identifier type = {0};
    sxml_type_description description = {0};
    if (!sxml_name_pool_find_name(
            state->name_pool,
            &(sxml_name_request){.namespace_uri = resolved.namespace_uri,
                                 .local_name = resolved.local_name},
            &name) ||
        !sxml_xpath_find_named_type(state->static_context, name, &type) ||
        sxml_type_registry_describe_type(state->type_registry, type,
                                         &description) != SXML_STATUS_OK) {
        return sxml_xpath_lowerer_report_static_error(
            state, type_node,
            SXML_BYTE_VIEW_FROM_LITERAL("XPST0051 the cast target type is not "
                                        "defined"));
    }
    if (type.index == SXML_TYPE_XS_NOTATION ||
        type.index == SXML_TYPE_XS_ANY_ATOMIC_TYPE ||
        type.index == SXML_TYPE_XS_ANY_SIMPLE_TYPE) {
        return sxml_xpath_lowerer_report_static_error(
            state, type_node,
            SXML_BYTE_VIEW_FROM_LITERAL(
                "XPST0080 the cast target type is abstract"));
    }
    sxml_emptiness is_atomic = {.is_empty = true};
    switch (description.variety) {
    case SXML_TYPE_VARIETY_CHOICE:
        /* A named item type stands for its definition (section 4.19.2). */
        status = choice_is_generalized_atomic(state, &description, &is_atomic);
        if (status != SXML_STATUS_OK || !is_atomic.is_empty) {
            return status != SXML_STATUS_OK
                       ? status
                       : sxml_xpath_lowerer_report_static_error(
                             state, type_node,
                             SXML_BYTE_VIEW_FROM_LITERAL(
                                 "XPST0080 the cast target is not a generalized atomic "
                                 "type"));
        }
        *target_type = type;
        return SXML_STATUS_OK;
    case SXML_TYPE_VARIETY_ATOMIC:
    case SXML_TYPE_VARIETY_LIST:
    case SXML_TYPE_VARIETY_UNION:
    case SXML_TYPE_VARIETY_ENUMERATION:
    case SXML_TYPE_VARIETY_MAP:
    case SXML_TYPE_VARIETY_ARRAY:
    case SXML_TYPE_VARIETY_RECORD:
        *target_type = type;
        return SXML_STATUS_OK;
    case SXML_TYPE_VARIETY_ANY_ITEM:
    case SXML_TYPE_VARIETY_NODE_TEST:
    case SXML_TYPE_VARIETY_JSON_NODE_TEST:
    case SXML_TYPE_VARIETY_FUNCTION:
        return sxml_xpath_lowerer_report_static_error(
            state, type_node,
            SXML_BYTE_VIEW_FROM_LITERAL("XPST0080 the cast target is not a simple, "
                                        "array, map or record type"));
    case SXML_TYPE_VARIETY_COMPLEX:
    case SXML_TYPE_VARIETY_ANY_SIMPLE:
        break;
    }
    /* XQuery 4.0, section 3.19.2: XQST0052 for a type that is not simple. */
    return sxml_xpath_lowerer_report_static_error(
        state, type_node,
        state->language == SXML_LANGUAGE_XQUERY
            ? SXML_BYTE_VIEW_FROM_LITERAL("XQST0052 the cast target is not a simple type")
            : SXML_BYTE_VIEW_FROM_LITERAL(
                  "XPST0051 the cast target is not a simple type"));
}

/* A literal or variable reference as an ATOM expression. */
static sxml_status
lower_atom_expression(sxml_xpath_lowerer *state,
                      sxml_xpath_lowering_node_in_block request,
                      sxml_ir_expression_index *expression) {
    sxml_ir_atom atom = {0};
    const sxml_status status = lower_atom_node(state, request.node, &atom);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return add_atom_expression(state, (atom_at){.node = request.node, .atom = atom},
                               expression);
}

/* "." (XPath 4.0, section 4.3.4). */
static sxml_status
lower_context_value(sxml_xpath_lowerer *state,
                    sxml_xpath_lowering_node_in_block request,
                    sxml_ir_expression_index *expression) {
    if (state->function->focus->kind == SXML_XPATH_LOWERING_FOCUS_KIND_ABSENT) {
        return add_absent_focus_raise(state, request.node, expression);
    }
    sxml_ir_atom atom = {0};
    const sxml_status status = sxml_xpath_lowerer_read_focus(
        state,
        (sxml_xpath_lowering_focus_read){
            .block = request.block,
            .node = request.node,
            .part = SXML_XPATH_LOWERING_FOCUS_PART_VALUE},
        &atom);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return add_atom_expression(state, (atom_at){.node = request.node, .atom = atom},
                               expression);
}

/* -------------------------------------------------------- The machine */

/*
 * Lowering without C recursion (D71). Each construct that lowers parts of
 * itself (operands, branches, bodies) is a procedure run by a frame: a
 * resumable step function and the locals it keeps between steps. A step
 * either finishes the frame, delivering its result, or asks for a part
 * with sxml_xpath_lowering_call_expression, sxml_xpath_lowering_call_atom,
 * sxml_xpath_lowering_call_body or sxml_xpath_lowering_call_focused_body, which
 * lowers the part at once when it needs no frame (a literal, a variable,
 * "."), or pushes a frame for it, and returns; the machine runs the frame
 * on top until it finishes, then the one below it again. So the nesting
 * of an expression costs frames in allocator memory, not C stack, and
 * maximum_expression_depth bounds them.
 *
 * Frames are allocated one by one and never move: a part's result is
 * written through a pointer into the frame (or scratch array) that asked
 * for it, and blocks and foci of a frame are pointed to by the frames
 * above it.
 */

typedef enum lowering_procedure {
    /* Left-recursive chains (see the file comment) and their links. */
    SXML_LOWERING_PROCEDURE_CHAIN,
    SXML_LOWERING_PROCEDURE_BOOLEAN_LINK,
    SXML_LOWERING_PROCEDURE_OTHERWISE_LINK,
    SXML_LOWERING_PROCEDURE_BINARY_LINK,
    SXML_LOWERING_PROCEDURE_PIPELINE_LINK,
    SXML_LOWERING_PROCEDURE_SIMPLE_MAP_LINK,
    SXML_LOWERING_PROCEDURE_ARROW_MAP,
    SXML_LOWERING_PROCEDURE_BUT_WITH_LINK,
    SXML_LOWERING_PROCEDURE_METHOD_CALL_LINK,
    /* Paths. */
    SXML_LOWERING_PROCEDURE_PATH_MAP,
    SXML_LOWERING_PROCEDURE_FILTER,
    SXML_LOWERING_PROCEDURE_AXIS_STEP,
    SXML_LOWERING_PROCEDURE_ABSOLUTE_PATH,
    SXML_LOWERING_PROCEDURE_LOOKUP,
    SXML_LOWERING_PROCEDURE_FOCUSED_BODY,
    /* Calls and functions. */
    SXML_LOWERING_PROCEDURE_FUNCTION_CALL,
    SXML_LOWERING_PROCEDURE_DYNAMIC_CALL,
    SXML_LOWERING_PROCEDURE_INLINE_FUNCTION,
    /* Other expressions. */
    SXML_LOWERING_PROCEDURE_BINDING,
    SXML_LOWERING_PROCEDURE_ATOM_LIST,
    SXML_LOWERING_PROCEDURE_MAP_CONSTRUCTOR,
    SXML_LOWERING_PROCEDURE_STRING_TEMPLATE,
    SXML_LOWERING_PROCEDURE_TYPED_EXPRESSION,
    SXML_LOWERING_PROCEDURE_IF,
    SXML_LOWERING_PROCEDURE_UNARY,
    /* An XPath AST lowered in the caller's scope (the embedding entry). */
    SXML_LOWERING_PROCEDURE_EMBEDDED,
} lowering_procedure;

/* The descriptor of a core procedure (see "Dispatch and run"). */
static const sxml_xpath_lowering_procedure *core_procedure(
    lowering_procedure procedure);

/* A frame to push. */
typedef struct frame_request {
    const sxml_xpath_lowering_procedure *procedure;
    sxml_ast_node_index node;
    sxml_xpath_lowering_block *block;
    bool is_body;
    sxml_xpath_lowering_destination destination;
    uint32_t depth_units;
} frame_request;

/* The locals start at this offset in a frame's allocation. */
#define FRAME_LOCALS_OFFSET                                                  \
    ((sizeof(sxml_xpath_lowering_frame) + alignof(max_align_t) - 1U) /       \
     alignof(max_align_t) * alignof(max_align_t))

static sxml_status push_frame(sxml_xpath_lowering_machine *machine,
                              const frame_request *request,
                              sxml_xpath_lowering_frame **frame) {
    sxml_xpath_lowerer *state = machine->state;
    size_t byte_count = 0;
    sxml_status status = sxml_size_add(
        FRAME_LOCALS_OFFSET, request->procedure->locals_size, &byte_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_allocate_scratch(
            state,
            (sxml_xpath_lowering_scratch_request){
                .element_count = byte_count,
                .element_size = 1,
                .element_alignment = alignof(max_align_t)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memset(memory, 0, byte_count);
    sxml_xpath_lowering_frame *new_frame = memory;
    new_frame->below = machine->top;
    new_frame->procedure = request->procedure;
    new_frame->depth_units = request->depth_units;
    new_frame->node = request->node;
    new_frame->is_body = request->is_body;
    new_frame->block = request->is_body ? &new_frame->own_block : request->block;
    new_frame->destination = request->destination;
    new_frame->locals = (uint8_t *)memory + FRAME_LOCALS_OFFSET;
    state->depth += request->depth_units;
    machine->top = new_frame;
    *frame = new_frame;
    return SXML_STATUS_OK;
}

static void pop_frame(sxml_xpath_lowering_machine *machine) {
    sxml_xpath_lowerer *state = machine->state;
    sxml_xpath_lowering_frame *frame = machine->top;
    machine->top = frame->below;
    state->depth -= frame->depth_units;
    for (size_t memory_index = 0;
         memory_index < SXML_XPATH_LOWERING_OWNED_MEMORY_COUNT;
         memory_index += 1) {
        sxml_xpath_lowerer_release_scratch(state,
                                           frame->owned_memory[memory_index]);
    }
    sxml_xpath_lowerer_release_scratch(state, frame);
}

sxml_status sxml_xpath_lowering_allocate_owned(
    sxml_xpath_lowering_machine *machine, sxml_xpath_lowering_frame *frame,
    sxml_xpath_lowering_owned_request request) {
    if (request.memory_index >= SXML_XPATH_LOWERING_OWNED_MEMORY_COUNT ||
        frame->owned_memory[request.memory_index] != NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return sxml_xpath_lowerer_allocate_scratch(
        machine->state, request.scratch,
        &frame->owned_memory[request.memory_index]);
}

/* Delivers result (an expression lowered for destination) as the
   destination asks: through the body's block first when the expression
   was lowered as a body, then bound in atom_block for an atom. */
typedef struct delivery {
    sxml_xpath_lowering_destination destination;
    /* The block result's LETs are in when it is a body; else NULL. */
    const sxml_xpath_lowering_block *body_block;
    sxml_ir_expression_index result;
} delivery;

static sxml_status deliver(sxml_xpath_lowerer *state, delivery request) {
    sxml_ir_expression_index result = request.result;
    if (request.body_block != NULL) {
        sxml_status status = sxml_xpath_lowerer_finish_block(
            state,
            (sxml_xpath_lowering_block_result){.block = *request.body_block,
                                               .result = result},
            &result);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if (request.destination.atom != NULL) {
        return sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){
                .block = request.destination.atom_block, .expression = result},
            request.destination.atom);
    }
    if (request.destination.expression == NULL) {
        /* A part's call without a destination. */
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *request.destination.expression = result;
    return SXML_STATUS_OK;
}

sxml_status sxml_xpath_lowering_finish_frame(
    sxml_xpath_lowering_machine *machine, sxml_xpath_lowering_frame *frame,
    sxml_ir_expression_index result) {
    frame->is_finished = true;
    return deliver(machine->state,
                   (delivery){.destination = frame->destination,
                              .body_block = frame->is_body ? &frame->own_block
                                                           : NULL,
                              .result = result});
}

static sxml_status report_depth_exceeded(const sxml_xpath_lowerer *state,
                                         sxml_ast_node_index node) {
    if (state->error_record != NULL) {
        state->error_record->diagnostic = (sxml_diagnostic){
            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                "the expression is nested deeper than "
                "maximum_expression_depth"),
            .location = state->ast == NULL
                            ? (sxml_source_location){.line_number = 0}
                            : sxml_ast_get_source_location(state->ast, node)};
    }
    return SXML_STATUS_LIMIT_EXCEEDED;
}

/* The core procedure lowering an expression of kind; false for kinds
   lowered at once (lower_leaf_expression). */
static bool procedure_of(sxml_ast_kind kind, lowering_procedure *procedure);

/* Lowers an expression that needs no frame into block. */
static sxml_status lower_leaf_expression(
    sxml_xpath_lowerer *state, sxml_xpath_lowering_node_in_block request,
    sxml_ir_expression_index *expression);

/* The rule of the first lowering part that serves the lowerer's language
   and lowers kind; NULL when no part does (the core lowers it). */
static const sxml_xpath_lowering_rule *find_part_rule(
    const sxml_xpath_lowerer *state, sxml_ast_kind kind) {
    const sxml_xpath_lowering_part_view parts = state->parts;
    for (size_t part_index = 0; part_index < parts.part_count;
         part_index += 1) {
        const sxml_xpath_lowering_part *part = parts.parts[part_index].part;
        if (part == NULL ||
            (part->languages & (sxml_language_set)state->language) == 0) {
            continue;
        }
        for (size_t rule_index = 0; rule_index < part->rule_count;
             rule_index += 1) {
            if (part->rules[rule_index].kind == kind) {
                return &part->rules[rule_index];
            }
        }
    }
    return NULL;
}

/* The lowering override of node of the lowerer's AST; NULL for none. */
static const sxml_xpath_lowering_override *find_override(const sxml_xpath_lowerer *state,
                                                         sxml_ast_node_index node) {
    const sxml_xpath_lowering_override_view view = state->overrides;
    for (size_t override_index = 0; override_index < view.override_count;
         override_index += 1) {
        const sxml_xpath_lowering_override *override = &view.overrides[override_index];
        if (override->ast == state->ast && override->node.value == node.value) {
            return override;
        }
    }
    return NULL;
}

/* Lowers call.node for call.destination: at once when it needs no frame,
   else by pushing its frame. Parentheses and the XPATH root hold their
   inner expression's levels of maximum_expression_depth but no frame of
   their own. A lowering part's rule for the kind comes before the core. */
sxml_status sxml_xpath_lowering_call_expression(
    sxml_xpath_lowering_machine *machine,
    sxml_xpath_lowering_expression_call call) {
    sxml_xpath_lowerer *state = machine->state;
    sxml_ast_node_index node = call.node;
    uint32_t depth_units = 0;
    for (;;) {
        if (state->depth + depth_units >= state->maximum_depth) {
            return report_depth_exceeded(state, node);
        }
        depth_units += 1;
        const sxml_ast_kind kind = node_of(state, node)->kind;
        sxml_ast_node_index inner = {.value = 0};
        if (kind == SXML_AST_KIND_XPATH) {
            inner = child_of(state, node, SXML_AST_FIELD_BODY);
            if (inner.value == 0) {
                /* Reported as unsupported at the missing node, as any
                   node of kind NONE. */
                node = inner;
                continue;
            }
        } else if (kind == SXML_AST_KIND_PARENTHESIZED_EXPRESSION ||
                   kind == SXML_AST_KIND_ENCLOSED_EXPRESSION) {
            inner = child_of(state, node, SXML_AST_FIELD_EXPRESSION);
        }
        if (inner.value == 0) {
            break;
        }
        node = inner;
    }
    const sxml_xpath_lowering_override *override = find_override(state, node);
    if (override != NULL) {
        if (override->procedure == NULL || override->procedure->step == NULL ||
            override->procedure->locals_size <
                sizeof(sxml_xpath_lowering_override_locals)) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        sxml_xpath_lowering_frame *frame = NULL;
        const sxml_status status =
            push_frame(machine,
                       &(frame_request){.procedure = override->procedure,
                                        .node = node,
                                        .block = call.block,
                                        .is_body = call.is_body,
                                        .destination = call.destination,
                                        .depth_units = depth_units},
                       &frame);
        if (status == SXML_STATUS_OK) {
            const sxml_xpath_lowering_override_locals initial = {
                .state = override->state, .number = override->number};
            memcpy(frame->locals, &initial, sizeof(initial));
        }
        return status;
    }
    const sxml_ast_kind kind = node_of(state, node)->kind;
    const sxml_xpath_lowering_rule *rule = find_part_rule(state, kind);
    const sxml_xpath_lowering_procedure *procedure = NULL;
    lowering_procedure core = SXML_LOWERING_PROCEDURE_CHAIN;
    if (rule != NULL) {
        if ((rule->procedure == NULL) == (rule->leaf == NULL)) {
            /* A rule has exactly one of the two. */
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        procedure = rule->procedure;
    } else if (procedure_of(kind, &core)) {
        procedure = core_procedure(core);
    }
    if (procedure == NULL) {
        sxml_xpath_lowering_block leaf_block = {{0}, {0}};
        const sxml_xpath_lowering_node_in_block leaf = {
            .block = call.is_body ? &leaf_block : call.block, .node = node};
        sxml_ir_expression_index result = {0};
        sxml_status status =
            rule != NULL ? rule->leaf(state, leaf, &result)
                         : lower_leaf_expression(state, leaf, &result);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return deliver(state,
                       (delivery){.destination = call.destination,
                                  .body_block = call.is_body ? &leaf_block : NULL,
                                  .result = result});
    }
    sxml_xpath_lowering_frame *frame = NULL;
    return push_frame(machine,
                      &(frame_request){.procedure = procedure,
                                       .node = node,
                                       .block = call.block,
                                       .is_body = call.is_body,
                                       .destination = call.destination,
                                       .depth_units = depth_units},
                      &frame);
}

sxml_status sxml_xpath_lowering_call_atom(sxml_xpath_lowering_machine *machine,
                                          sxml_xpath_lowering_atom_call call) {
    sxml_xpath_lowerer *state = machine->state;
    const sxml_ast_kind kind = node_of(state, call.node)->kind;
    if (is_atom_kind(kind)) {
        return lower_atom_node(state, call.node, call.atom);
    }
    if (kind == SXML_AST_KIND_CONTEXT_VALUE_REFERENCE) {
        return sxml_xpath_lowerer_read_focus(
            state,
            (sxml_xpath_lowering_focus_read){
                .block = call.block,
                .node = call.node,
                .part = SXML_XPATH_LOWERING_FOCUS_PART_VALUE},
            call.atom);
    }
    return sxml_xpath_lowering_call_expression(
        machine,
        (sxml_xpath_lowering_expression_call){
            .node = call.node,
            .block = call.block,
            .is_body = false,
            .destination = {.atom = call.atom, .atom_block = call.block}});
}

sxml_status sxml_xpath_lowering_call_body(sxml_xpath_lowering_machine *machine,
                                          sxml_ast_node_index node,
                                          sxml_ir_expression_index *expression) {
    return sxml_xpath_lowering_call_expression(
        machine,
        (sxml_xpath_lowering_expression_call){
            .node = node,
            .block = NULL,
            .is_body = true,
            .destination = {.expression = expression}});
}

/* Pushes a frame for a part of a construct (no level of
   maximum_expression_depth of its own) and writes it to *frame. */
typedef struct part_frame_request {
    lowering_procedure procedure;
    sxml_ast_node_index node;
    sxml_xpath_lowering_block *block;
    sxml_xpath_lowering_destination destination;
    /* The step it starts at. */
    uint32_t step;
} part_frame_request;

static sxml_status push_part_frame(sxml_xpath_lowering_machine *machine,
                                   part_frame_request request,
                                   sxml_xpath_lowering_frame **frame) {
    sxml_status status = push_frame(
        machine,
        &(frame_request){.procedure = core_procedure(request.procedure),
                         .node = request.node,
                         .block = request.block,
                         .is_body = false,
                         .destination = request.destination,
                         .depth_units = 0},
        frame);
    if (status == SXML_STATUS_OK) {
        (*frame)->step = request.step;
    }
    return status;
}

sxml_status sxml_xpath_lowering_push_procedure(
    sxml_xpath_lowering_machine *machine,
    const sxml_xpath_lowering_procedure_call *call,
    sxml_xpath_lowering_frame **frame) {
    sxml_xpath_lowerer *state = machine->state;
    if (call->procedure == NULL || call->procedure->step == NULL ||
        call->initial_locals.byte_count > call->procedure->locals_size ||
        (call->initial_locals.byte_count > 0 &&
         call->initial_locals.bytes == NULL) ||
        (!call->is_body && call->block == NULL)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (state->depth >= state->maximum_depth) {
        return report_depth_exceeded(state, call->node);
    }
    sxml_xpath_lowering_frame *new_frame = NULL;
    sxml_status status = push_frame(
        machine,
        &(frame_request){.procedure = call->procedure,
                         .node = call->node,
                         .block = call->block,
                         .is_body = call->is_body,
                         .destination = call->destination,
                         .depth_units = 1},
        &new_frame);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (call->initial_locals.byte_count > 0) {
        memcpy(new_frame->locals, call->initial_locals.bytes,
               call->initial_locals.byte_count);
    }
    *frame = new_frame;
    return SXML_STATUS_OK;
}

/* ----------------------------------------------------------- Embedding */

/* Checks a static context against the rules of
   sxml_static_context_configuration (see "Entry points"). */
static sxml_status check_static_context(const sxml_xpath_static_context *context);
static sxml_status check_embedded_static_context(sxml_xpath_lowerer *lowerer,
                                                 const sxml_xpath_static_context *context);

static bool allocators_are_equal(sxml_allocator first, sxml_allocator second) {
    return first.state == second.state && first.operations == second.operations;
}

/* An XPath AST lowered in the caller's scope: the lowerer's AST, static
   context and focus are the embedding's until the expression is lowered,
   then the caller's again. The caller's flags of variable subtrees wait in
   owned_memory[0], so a failure releases them with the frame. */
typedef struct embedded_locals {
    sxml_xpath_lowering_embedding embedding;
    bool is_body;
    const sxml_ast *outer_ast;
    const sxml_xpath_static_context *outer_static_context;
    sxml_xpath_lowering_focus *outer_focus;
    sxml_xpath_lowering_focus *outer_embedding_focus;
    const sxml_xpath_lowering_function *outer_embedding_function;
    sxml_ir_expression_index result;
} embedded_locals;

sxml_status sxml_xpath_lowering_call_embedded(
    sxml_xpath_lowering_machine *machine,
    const sxml_xpath_lowering_embedded_call *call) {
    const sxml_xpath_lowerer *state = machine->state;
    const sxml_xpath_lowering_embedding *embedding = &call->embedding;
    if (state->function == NULL || embedding->ast == NULL ||
        embedding->node.value >= embedding->ast->node_count ||
        (!call->is_body && call->block == NULL)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_xpath_static_context *context = embedding->static_context;
    if (context != NULL) {
        if (context->item_heap != state->item_heap ||
            !allocators_are_equal(context->allocator, state->allocator)) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        const sxml_status status = check_embedded_static_context(machine->state, context);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    sxml_xpath_lowering_frame *frame = NULL;
    const sxml_status status = push_frame(
        machine,
        &(frame_request){
            .procedure = core_procedure(SXML_LOWERING_PROCEDURE_EMBEDDED),
            .node = {.value = 0},
            .block = call->block,
            .is_body = false,
            .destination = call->destination,
            .depth_units = 0},
        &frame);
    if (status == SXML_STATUS_OK) {
        embedded_locals *locals = frame->locals;
        locals->embedding = *embedding;
        locals->is_body = call->is_body;
    }
    return status;
}

static sxml_status continue_embedded(sxml_xpath_lowering_machine *machine,
                                     sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    embedded_locals *locals = frame->locals;
    const sxml_xpath_lowering_embedding *embedding = &locals->embedding;
    if (frame->step == 0) {
        frame->step = 1;
        locals->outer_ast = state->ast;
        locals->outer_static_context = state->static_context;
        frame->owned_memory[0] = state->has_variable_reference;
        state->has_variable_reference = NULL;
        state->ast = embedding->ast;
        if (embedding->static_context != NULL) {
            state->static_context = embedding->static_context;
        }
        if (embedding->focus != NULL) {
            locals->outer_focus = state->function->focus;
            state->function->focus = embedding->focus;
        }
        locals->outer_embedding_focus = state->embedding_focus;
        locals->outer_embedding_function = state->embedding_function;
        state->embedding_focus = state->function->focus;
        state->embedding_function = state->function;
        return sxml_xpath_lowering_call_expression(
            machine,
            (sxml_xpath_lowering_expression_call){
                .node = embedding->node.value == 0 ? embedding->ast->root
                                                   : embedding->node,
                .block = frame->block,
                .is_body = locals->is_body,
                .destination = {.expression = &locals->result}});
    }
    sxml_xpath_lowerer_release_scratch(state, state->has_variable_reference);
    state->has_variable_reference = frame->owned_memory[0];
    frame->owned_memory[0] = NULL;
    state->ast = locals->outer_ast;
    state->static_context = locals->outer_static_context;
    if (embedding->focus != NULL) {
        state->function->focus = locals->outer_focus;
    }
    state->embedding_focus = locals->outer_embedding_focus;
    state->embedding_function = locals->outer_embedding_function;
    return sxml_xpath_lowering_finish_frame(machine, frame, locals->result);
}

/* ------------------------------------------------------- Focused body */

/* A body lowered with a new focus of kind SLOTS (lower_focused_body). */
typedef struct focused_body_locals {
    sxml_ir_focus preset_slots;
    sxml_xpath_lowering_focus focus;
    sxml_xpath_lowering_focus *outer_focus;
    sxml_ir_expression_index body;
} focused_body_locals;

sxml_status sxml_xpath_lowering_call_focused_body(sxml_xpath_lowering_machine *machine,
                                     sxml_xpath_lowering_focused_call call) {
    sxml_xpath_lowering_frame *frame = NULL;
    sxml_status status = push_part_frame(
        machine,
        (part_frame_request){.procedure = SXML_LOWERING_PROCEDURE_FOCUSED_BODY,
                             .node = call.node,
                             .block = NULL,
                             .destination = {.focused = call.result},
                             .step = 0},
        &frame);
    if (status == SXML_STATUS_OK) {
        focused_body_locals *locals = frame->locals;
        locals->preset_slots = call.preset_slots;
    }
    return status;
}

static sxml_status continue_focused_body(sxml_xpath_lowering_machine *machine,
                                         sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    focused_body_locals *locals = frame->locals;
    if (frame->step == 0) {
        frame->step = 1;
        locals->focus = (sxml_xpath_lowering_focus){
            .kind = SXML_XPATH_LOWERING_FOCUS_KIND_SLOTS,
            .slots = locals->preset_slots};
        locals->outer_focus = state->function->focus;
        state->function->focus = &locals->focus;
        return sxml_xpath_lowering_call_body(machine, frame->node, &locals->body);
    }
    state->function->focus = locals->outer_focus;
    frame->is_finished = true;
    *frame->destination.focused = (sxml_xpath_lowering_focused_result){
        .body = locals->body, .focus = locals->focus.slots};
    return SXML_STATUS_OK;
}

/* --------------------------------------------------------------- Paths */

/* FILTER of input by the expression of predicate (XPath 4.0, 4.4.1);
   the frame's node is where the FILTER is. */
typedef struct filter_locals {
    sxml_ir_atom input;
    sxml_ast_node_index predicate;
    sxml_xpath_lowering_focused_result predicate_body;
} filter_locals;

typedef struct filter_request {
    sxml_ast_node_index node;
    sxml_ir_atom input;
    sxml_ast_node_index predicate;
} filter_request;

static sxml_status push_filter(sxml_xpath_lowering_machine *machine,
                               filter_request request,
                               sxml_ir_expression_index *expression) {
    sxml_xpath_lowering_frame *frame = NULL;
    sxml_status status = push_part_frame(
        machine,
        (part_frame_request){.procedure = SXML_LOWERING_PROCEDURE_FILTER,
                             .node = request.node,
                             .block = NULL,
                             .destination = {.expression = expression},
                             .step = 0},
        &frame);
    if (status == SXML_STATUS_OK) {
        filter_locals *locals = frame->locals;
        locals->input = request.input;
        locals->predicate = request.predicate;
    }
    return status;
}

static sxml_status continue_filter(sxml_xpath_lowering_machine *machine,
                                   sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    filter_locals *locals = frame->locals;
    if (frame->step == 0) {
        frame->step = 1;
        return sxml_xpath_lowering_call_focused_body(
            machine,
            (sxml_xpath_lowering_focused_call){.node = child_of(state, locals->predicate,
                                            SXML_AST_FIELD_EXPRESSION),
                           .preset_slots = {{0}, {0}, {0}},
                           .result = &locals->predicate_body});
    }
    sxml_ir_expression_index result = {0};
    sxml_status status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = frame->node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_FILTER,
                           .filter = {.input = locals->input,
                                      .focus = locals->predicate_body.focus,
                                      .predicate = locals->predicate_body.body}}},
        &result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* "E1/E2" over the atom of E1 (XPath 4.0, section 4.6.3): MAP binding
   each item as the focus, then DOCUMENT_ORDER. */
typedef struct path_map_locals {
    sxml_ir_atom input;
    sxml_ast_node_index right;
    sxml_xpath_lowering_focused_result body;
} path_map_locals;

typedef struct path_map_request {
    sxml_ast_node_index node;
    sxml_xpath_lowering_block *block;
    sxml_ir_atom input;
    sxml_ast_node_index right;
} path_map_request;

static sxml_status push_path_map(sxml_xpath_lowering_machine *machine,
                                 path_map_request request,
                                 sxml_ir_expression_index *expression) {
    sxml_xpath_lowering_frame *frame = NULL;
    sxml_status status = push_part_frame(
        machine,
        (part_frame_request){.procedure = SXML_LOWERING_PROCEDURE_PATH_MAP,
                             .node = request.node,
                             .block = request.block,
                             .destination = {.expression = expression},
                             .step = 0},
        &frame);
    if (status == SXML_STATUS_OK) {
        path_map_locals *locals = frame->locals;
        locals->input = request.input;
        locals->right = request.right;
    }
    return status;
}

static sxml_status continue_path_map(sxml_xpath_lowering_machine *machine,
                                     sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    path_map_locals *locals = frame->locals;
    if (frame->step == 0) {
        frame->step = 1;
        return sxml_xpath_lowering_call_focused_body(
            machine, (sxml_xpath_lowering_focused_call){.node = locals->right,
                                    .preset_slots = {{0}, {0}, {0}},
                                    .result = &locals->body});
    }
    sxml_ir_expression_index map = {0};
    sxml_status status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = frame->node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_MAP,
                           .map = {.input = locals->input,
                                   .focus = locals->body.focus,
                                   .body = locals->body.body,
                                   .flags = SXML_IR_MAP_REQUIRES_NODES}}},
        &map);
    sxml_ir_atom mapped = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = frame->block,
                                                      .expression = map},
            &mapped);
    }
    sxml_ir_expression_index ordered = {0};
    if (status == SXML_STATUS_OK) {
        status = add_document_order(
            state, (atom_at){.node = frame->node, .atom = mapped}, &ordered);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, ordered);
}

/* An axis step (XPath 4.0, section 4.6.4) with its predicates. */
typedef struct axis_step_locals {
    sxml_axis axis;
    /* "item::" (XPath 4.0, section 4.7.4), lowered over the child axis. */
    bool is_item_axis;
    sxml_ir_expression_index result;
    /* The next predicate. */
    sxml_ast_node_index predicate;
    /* A dynamic node test's value, lowered with an absent focus. */
    sxml_ir_atom selector;
    sxml_xpath_lowering_focus absent_focus;
    sxml_xpath_lowering_focus *outer_focus;
} axis_step_locals;

/* Steps of an axis step frame. */
enum {
    SXML_LOWERING_AXIS_STEP_STEP_BEGIN = 0,
    SXML_LOWERING_AXIS_STEP_STEP_SELECTOR = 1,
    SXML_LOWERING_AXIS_STEP_STEP_PREDICATES = 2,
};

/* An expression of the unit at node, bound in block. */
typedef struct expression_in_block {
    sxml_xpath_lowering_block *block;
    sxml_ast_node_index node;
    sxml_ir_expression expression;
} expression_in_block;

static sxml_status bind_new_expression(sxml_xpath_lowerer *state,
                                       expression_in_block request,
                                       sxml_ir_atom *atom) {
    sxml_ir_expression_index index = {0};
    sxml_status status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){.node = request.node,
                                                .expression = request.expression},
        &index);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_bind_expression(
        state,
        (sxml_xpath_lowering_expression_in_block){.block = request.block,
                                                  .expression = index},
        atom);
}

/* Ends block with an expression that is just atom. */
typedef struct atom_block_result {
    sxml_xpath_lowering_block *block;
    sxml_ast_node_index node;
    sxml_ir_atom atom;
} atom_block_result;

static sxml_status finish_atom_block(sxml_xpath_lowerer *state,
                                     atom_block_result request,
                                     sxml_ir_expression_index *expression) {
    sxml_ir_expression_index result = {0};
    sxml_status status = add_atom_expression(
        state, (atom_at){.node = request.node, .atom = request.atom}, &result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_finish_block(
        state,
        (sxml_xpath_lowering_block_result){.block = *request.block,
                                           .result = result},
        expression);
}

/* An integer constant. */
static sxml_status add_integer_atom(sxml_xpath_lowerer *state, int64_t value,
                                    sxml_ir_atom *atom) {
    return sxml_xpath_lowerer_add_item_constant(
        state, sxml_atomic_item_from_integer(value), atom);
}

/*
 * "item::T" from each origin G (XPath 4.0, section 4.7.5.1, "Axes"): the
 * JNodes of the child axis when ·jvalue·(G) has two or more items, none
 * when it is empty, else one JNode J with ·jkey· 1 and ·jvalue·
 * ·jvalue·(G) and ·jparent· G, which is not a child of G: the internal row
 * sxml_item_node_function makes it, and a self step applies the node test.
 * An XNode origin raises XPTY0004 before fn:jvalue runs.
 */
static sxml_status add_item_axis_step(sxml_xpath_lowerer *state, step_request request,
                                      sxml_ir_expression_index *expression) {
    sxml_ir_slot origin = {0};
    sxml_status status = sxml_xpath_lowerer_add_slot(state, &origin);
    sxml_xpath_lowering_block body_block = {{0}, {0}};
    sxml_ir_atom origin_atom = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_coerce_atom(
            state,
            (sxml_xpath_lowering_coercion_request){
                .block = &body_block,
                .node = request.node,
                .value = sxml_ir_slot_atom(origin),
                .sequence_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_JSON_NODE),
                                  .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
                .role = SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT},
            &origin_atom);
    }
    sxml_ir_atom value = {0};
    if (status == SXML_STATUS_OK) {
        status = bind_builtin_call(
            state,
            &(builtin_call_request){
                .function = {.node = request.node,
                             .local_name = SXML_BYTE_VIEW_FROM_LITERAL("jvalue"),
                             .arity = 1},
                .block = &body_block,
                .arguments = {.atoms = &origin_atom, .atom_count = 1}},
            &value);
    }
    sxml_ir_atom count = {0};
    if (status == SXML_STATUS_OK) {
        status = bind_builtin_call(
            state,
            &(builtin_call_request){
                .function = {.node = request.node,
                             .local_name = SXML_BYTE_VIEW_FROM_LITERAL("count"),
                             .arity = 1},
                .block = &body_block,
                .arguments = {.atoms = &value, .atom_count = 1}},
            &count);
    }
    sxml_ir_atom two = {0};
    sxml_ir_atom zero = {0};
    if (status == SXML_STATUS_OK) {
        status = add_integer_atom(state, 2, &two);
    }
    if (status == SXML_STATUS_OK) {
        status = add_integer_atom(state, 0, &zero);
    }
    sxml_ir_atom is_sequence = {0};
    if (status == SXML_STATUS_OK) {
        status = bind_new_expression(
            state,
            (expression_in_block){
                .block = &body_block,
                .node = request.node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_BINARY,
                    .binary = {.operator =
                                   SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL,
                               .left_operand = count,
                               .right_operand = two}}},
            &is_sequence);
    }
    sxml_ir_expression_index children = {0};
    if (status == SXML_STATUS_OK) {
        status = add_step(state,
                          (step_request){.block = &body_block,
                                         .node = request.node,
                                         .origin = origin_atom,
                                         .axis = SXML_AXIS_CHILD,
                                         .node_test = request.node_test,
                                         .has_qualified_name_test =
                                             request.has_qualified_name_test,
                                         .is_xnode_type_test = request.is_xnode_type_test},
                          &children);
    }
    /* Not a sequence: empty, or the one item as a JNode. */
    sxml_xpath_lowering_block other_block = {{0}, {0}};
    sxml_ir_atom is_empty = {0};
    if (status == SXML_STATUS_OK) {
        status = bind_new_expression(
            state,
            (expression_in_block){
                .block = &other_block,
                .node = request.node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_BINARY,
                    .binary = {.operator = SXML_IR_BINARY_OPERATOR_VALUE_EQUAL,
                               .left_operand = count,
                               .right_operand = zero}}},
            &is_empty);
    }
    sxml_ir_expression_index empty = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_empty_sequence(state, request.node, &empty);
    }
    sxml_xpath_lowering_block single_block = {{0}, {0}};
    sxml_ir_atom_list arguments = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_atoms(
            state->unit, (sxml_ir_atom_view){.atoms = &origin_atom, .atom_count = 1},
            &arguments);
    }
    sxml_ir_atom item_node = {0};
    if (status == SXML_STATUS_OK) {
        status = bind_new_expression(
            state,
            (expression_in_block){
                .block = &single_block,
                .node = request.node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_STATIC_CALL,
                    .static_call = {.target = {.target_kind =
                                                   SXML_IR_FUNCTION_TARGET_KIND_NATIVE,
                                               .native_function = &sxml_item_node_function},
                                    .arguments = arguments}}},
            &item_node);
    }
    sxml_ir_expression_index single = {0};
    if (status == SXML_STATUS_OK) {
        status = add_step(state,
                          (step_request){.block = &single_block,
                                         .node = request.node,
                                         .origin = item_node,
                                         .axis = SXML_AXIS_SELF,
                                         .node_test = request.node_test,
                                         .has_qualified_name_test =
                                             request.has_qualified_name_test,
                                         .is_xnode_type_test = request.is_xnode_type_test},
                          &single);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state,
            (sxml_xpath_lowering_block_result){.block = single_block,
                                               .result = single},
            &single);
    }
    sxml_ir_expression_index other = {0};
    if (status == SXML_STATUS_OK) {
        status = add_conditional(state,
                                 (conditional_request){.node = request.node,
                                                       .condition = is_empty,
                                                       .then_branch = empty,
                                                       .else_branch = single},
                                 &other);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state,
            (sxml_xpath_lowering_block_result){.block = other_block,
                                               .result = other},
            &other);
    }
    sxml_ir_expression_index body = {0};
    if (status == SXML_STATUS_OK) {
        status = add_conditional(state,
                                 (conditional_request){.node = request.node,
                                                       .condition = is_sequence,
                                                       .then_branch = children,
                                                       .else_branch = other},
                                 &body);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state,
            (sxml_xpath_lowering_block_result){.block = body_block, .result = body},
            &body);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = request.node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_MAP,
                           .map = {.input = request.origin,
                                   .focus = {.context_value = origin},
                                   .body = body,
                                   .flags = SXML_IR_MAP_IS_AXIS_STEP}}},
        expression);
}

/* The keys a dynamic node test compares with a node c (XPath 4.0,
   section 4.7.5.3 and 4.7.5.4): fn:jkey(c) of a JNode, fn:node-name(c)
   and fn:local-name(c) of an XNode. */
static sxml_status bind_node_keys(sxml_xpath_lowerer *state, step_request request,
                                  sxml_ir_atom *keys) {
    const sxml_ir_atom node = request.origin;
    sxml_xpath_lowering_block *block = request.block;
    sxml_ir_atom is_json_node = {0};
    sxml_status status = bind_new_expression(
        state,
        (expression_in_block){
            .block = block,
            .node = request.node,
            .expression = {
                .expression_kind = SXML_IR_EXPRESSION_KIND_INSTANCE_OF,
                .type_test = {.value = node,
                              .sequence_type = {
                                  .item_type = sxml_builtin_type_identifier(
                                      SXML_TYPE_JSON_NODE),
                                  .occurrence = SXML_OCCURRENCE_EXACTLY_ONE}}}},
        &is_json_node);
    sxml_xpath_lowering_block json_block = {{0}, {0}};
    sxml_ir_atom json_key = {0};
    if (status == SXML_STATUS_OK) {
        status = bind_builtin_call(
            state,
            &(builtin_call_request){
                .function = {.node = request.node,
                             .local_name = SXML_BYTE_VIEW_FROM_LITERAL("jkey"),
                             .arity = 1},
                .block = &json_block,
                .arguments = {.atoms = &node, .atom_count = 1}},
            &json_key);
    }
    sxml_ir_expression_index json_keys = {0};
    if (status == SXML_STATUS_OK) {
        status = finish_atom_block(
            state,
            (atom_block_result){.block = &json_block,
                                .node = request.node,
                                .atom = json_key},
            &json_keys);
    }
    sxml_xpath_lowering_block xml_block = {{0}, {0}};
    sxml_ir_atom names[2] = {{0}, {0}};
    if (status == SXML_STATUS_OK) {
        status = bind_builtin_call(
            state,
            &(builtin_call_request){
                .function = {.node = request.node,
                             .local_name = SXML_BYTE_VIEW_FROM_LITERAL("node-name"),
                             .arity = 1},
                .block = &xml_block,
                .arguments = {.atoms = &node, .atom_count = 1}},
            &names[0]);
    }
    if (status == SXML_STATUS_OK) {
        status = bind_builtin_call(
            state,
            &(builtin_call_request){
                .function = {.node = request.node,
                             .local_name = SXML_BYTE_VIEW_FROM_LITERAL("local-name"),
                             .arity = 1},
                .block = &xml_block,
                .arguments = {.atoms = &node, .atom_count = 1}},
            &names[1]);
    }
    sxml_ir_atom_list name_list = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_atoms(
            state->unit, (sxml_ir_atom_view){.atoms = names, .atom_count = 2},
            &name_list);
    }
    sxml_ir_expression_index xml_keys = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = request.node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_SEQUENCE,
                               .sequence = name_list}},
            &xml_keys);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state,
            (sxml_xpath_lowering_block_result){.block = xml_block,
                                               .result = xml_keys},
            &xml_keys);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return bind_new_expression(
        state,
        (expression_in_block){
            .block = block,
            .node = request.node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_CONDITIONAL,
                           .conditional = {.condition = is_json_node,
                                           .then_branch = json_keys,
                                           .else_branch = xml_keys}}},
        keys);
}

/* The FILTER of a dynamic node test over the nodes of a step: a node
   passes when one of its keys is atomic-equal to an item of the
   selector's value (XPath 4.0, sections 4.7.5.3 and 4.7.5.4). */
typedef struct dynamic_test_request {
    sxml_xpath_lowering_block *block;
    sxml_ast_node_index node;
    sxml_ir_atom input;
    sxml_ir_atom selector;
} dynamic_test_request;

static sxml_status add_dynamic_test_filter(sxml_xpath_lowerer *state,
                                           dynamic_test_request request,
                                           sxml_ir_expression_index *expression) {
    sxml_ir_atom selector = {0};
    sxml_status status = sxml_xpath_lowerer_coerce_atom(
        state,
        (sxml_xpath_lowering_coercion_request){
            .block = request.block,
            .node = request.node,
            .value = request.selector,
            .sequence_type = {.item_type = sxml_builtin_type_identifier(
                                  SXML_TYPE_XS_ANY_ATOMIC_TYPE),
                              .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE},
            .role = SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT},
        &selector);
    sxml_ir_slot node = {0};
    sxml_ir_slot wanted = {0};
    sxml_ir_slot key = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_slot(state, &node);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_slot(state, &wanted);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_slot(state, &key);
    }
    sxml_xpath_lowering_block predicate_block = {{0}, {0}};
    sxml_ir_atom keys = {0};
    if (status == SXML_STATUS_OK) {
        status = bind_node_keys(state,
                                (step_request){.block = &predicate_block,
                                               .node = request.node,
                                               .origin = sxml_ir_slot_atom(node)},
                                &keys);
    }
    sxml_xpath_lowering_block condition_block = {{0}, {0}};
    sxml_ir_atom is_equal = {0};
    if (status == SXML_STATUS_OK) {
        const sxml_ir_atom arguments[2] = {sxml_ir_slot_atom(wanted), sxml_ir_slot_atom(key)};
        status = bind_builtin_call(
            state,
            &(builtin_call_request){
                .function = {.node = request.node,
                             .local_name = SXML_BYTE_VIEW_FROM_LITERAL("atomic-equal"),
                             .arity = 2},
                .block = &condition_block,
                .arguments = {.atoms = arguments, .atom_count = 2}},
            &is_equal);
    }
    sxml_ir_expression_index condition = {0};
    if (status == SXML_STATUS_OK) {
        status = finish_atom_block(state,
                                   (atom_block_result){.block = &condition_block,
                                                       .node = request.node,
                                                       .atom = is_equal},
                                   &condition);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = request.node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_QUANTIFIED,
                               .quantified = {.quantifier = SXML_IR_QUANTIFIER_SOME,
                                              .input = keys,
                                              .variable = key,
                                              .condition = condition}}},
            &condition);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = request.node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_QUANTIFIED,
                               .quantified = {.quantifier = SXML_IR_QUANTIFIER_SOME,
                                              .input = selector,
                                              .variable = wanted,
                                              .condition = condition}}},
            &condition);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state,
            (sxml_xpath_lowering_block_result){.block = predicate_block,
                                               .result = condition},
            &condition);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = request.node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_FILTER,
                           .filter = {.input = request.input,
                                      .focus = {.context_value = node},
                                      .predicate = condition}}},
        expression);
}

/* The STEP (or the item axis's MAP) of the frame's step from the focus
   value, with node_test; the result goes to locals->result. */
static sxml_status add_axis_step_expression(sxml_xpath_lowerer *state,
                                            sxml_xpath_lowering_frame *frame,
                                            sxml_type_identifier node_test) {
    axis_step_locals *locals = frame->locals;
    sxml_ir_atom origin = {0};
    sxml_status status = sxml_xpath_lowerer_read_focus(
        state,
        (sxml_xpath_lowering_focus_read){.block = frame->block,
                                         .node = frame->node,
                                         .part = SXML_XPATH_LOWERING_FOCUS_PART_VALUE},
        &origin);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    /* An NCName and Q{}N name the same node test; on JNodes they differ
       (XPath 4.0, section 4.7.5.4). */
    const sxml_ast_kind test_kind =
        node_of(state, child_of(state, frame->node, SXML_AST_FIELD_TEST))->kind;
    const step_request request = {
        .block = frame->block,
        .node = frame->node,
        .origin = origin,
        .axis = locals->axis,
        .node_test = node_test,
        .has_qualified_name_test = test_kind == SXML_AST_KIND_PREFIXED_NAME ||
                                   test_kind == SXML_AST_KIND_URI_QUALIFIED_NAME,
        .is_xnode_type_test = test_kind == SXML_AST_KIND_ELEMENT_NODE_TYPE ||
                              test_kind == SXML_AST_KIND_SCHEMA_ELEMENT_NODE_TYPE};
    return locals->is_item_axis
               ? add_item_axis_step(state, request, &locals->result)
               : add_step(state, request, &locals->result);
}

static sxml_status begin_axis_step(sxml_xpath_lowering_machine *machine,
                                   sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    axis_step_locals *locals = frame->locals;
    const sxml_ast_node_index node = frame->node;
    const sxml_ast_node *step = node_of(state, node);
    const sxml_ast_node_index test = child_of(state, node, SXML_AST_FIELD_TEST);
    const sxml_ast_kind test_kind = node_of(state, test)->kind;
    sxml_axis axis = SXML_AXIS_CHILD;
    if (step->detail.axis == SXML_AST_AXIS_NONE) {
        /* XPath 4.0, section 4.6.5: the default axis is attribute for an
           attribute test, namespace for a namespace-node() test, child
           otherwise. */
        if (test_kind == SXML_AST_KIND_ATTRIBUTE_NODE_TYPE ||
            test_kind == SXML_AST_KIND_SCHEMA_ATTRIBUTE_NODE_TYPE) {
            axis = SXML_AXIS_ATTRIBUTE;
        } else if (test_kind == SXML_AST_KIND_NAMESPACE_NODE_TYPE) {
            /* XQuery 4.0, section 4.6.5: XQuery has no namespace axis,
               so this step is XQST0134 there (Axes112). */
            if (state->language == SXML_LANGUAGE_XQUERY) {
                return sxml_xpath_lowerer_report_static_error(
                    state, node,
                    SXML_BYTE_VIEW_FROM_LITERAL("XQST0134 XQuery has no namespace axis, the "
                                                "default axis of a namespace-node() step"));
            }
            axis = SXML_AXIS_NAMESPACE;
        }
    } else if (step->detail.axis == SXML_AST_AXIS_ITEM) {
        locals->is_item_axis = true;
    } else if (!axis_of(step->detail.axis, &axis)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    locals->axis = axis;
    locals->predicate = child_of(state, node, SXML_AST_FIELD_PREDICATE);
    if (test_kind == SXML_AST_KIND_DYNAMIC_NODE_TEST) {
        /* XPath 4.0, section 4.7.5.3: the selector is evaluated with an
           absent focus (reading it raises XPDY0002). */
        frame->step = SXML_LOWERING_AXIS_STEP_STEP_SELECTOR;
        locals->absent_focus = (sxml_xpath_lowering_focus){
            .kind = SXML_XPATH_LOWERING_FOCUS_KIND_ABSENT};
        locals->outer_focus = state->function->focus;
        state->function->focus = &locals->absent_focus;
        return sxml_xpath_lowering_call_atom(
            machine,
            (sxml_xpath_lowering_atom_call){
                .node = child_of(state, test, SXML_AST_FIELD_EXPRESSION),
                .block = frame->block,
                .atom = &locals->selector});
    }
    frame->step = SXML_LOWERING_AXIS_STEP_STEP_PREDICATES;
    sxml_type_identifier node_test = {0};
    sxml_status status = resolve_node_test(
        state, (node_test_request){.test = test, .axis = axis}, &node_test);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return add_axis_step_expression(state, frame, node_test);
}

/* After a dynamic node test's selector: the step with "*" of the axis's
   principal node kind (all JNodes match it), then the dynamic test. */
static sxml_status finish_dynamic_node_test(sxml_xpath_lowering_machine *machine,
                                            sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    axis_step_locals *locals = frame->locals;
    state->function->focus = locals->outer_focus;
    frame->step = SXML_LOWERING_AXIS_STEP_STEP_PREDICATES;
    const sxml_node_kind principal_kind =
        locals->axis == SXML_AXIS_ATTRIBUTE   ? SXML_NODE_KIND_ATTRIBUTE
        : locals->axis == SXML_AXIS_NAMESPACE ? SXML_NODE_KIND_NAMESPACE
                                              : SXML_NODE_KIND_ELEMENT;
    sxml_type_identifier node_test = {0};
    sxml_status status = sxml_type_registry_register_item_type(
        state->type_registry,
        &(sxml_type_description){
            .variety = SXML_TYPE_VARIETY_NODE_TEST,
            .variety_details = {
                .node_test = {.node_kind = principal_kind,
                              .name_test = {.name_test_kind =
                                                SXML_NAME_TEST_KIND_ANY_NAME}}}},
        &node_test);
    if (status == SXML_STATUS_OK) {
        status = add_axis_step_expression(state, frame, node_test);
    }
    sxml_ir_atom input = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = frame->block,
                                                      .expression = locals->result},
            &input);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return add_dynamic_test_filter(state,
                                   (dynamic_test_request){.block = frame->block,
                                                          .node = frame->node,
                                                          .input = input,
                                                          .selector = locals->selector},
                                   &locals->result);
}

static sxml_status continue_axis_step(sxml_xpath_lowering_machine *machine,
                                      sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    axis_step_locals *locals = frame->locals;
    if (frame->step == SXML_LOWERING_AXIS_STEP_STEP_BEGIN) {
        return begin_axis_step(machine, frame);
    }
    if (frame->step == SXML_LOWERING_AXIS_STEP_STEP_SELECTOR) {
        return finish_dynamic_node_test(machine, frame);
    }
    if (locals->predicate.value != 0) {
        const sxml_ast_node_index predicate = locals->predicate;
        locals->predicate = next_of(state, predicate);
        sxml_ir_atom input = {0};
        sxml_status status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){
                .block = frame->block, .expression = locals->result},
            &input);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return push_filter(machine,
                           (filter_request){.node = predicate,
                                            .input = input,
                                            .predicate = predicate},
                           &locals->result);
    }
    if (is_reverse_axis(locals->axis)) {
        /* A step's value is in document order (XPath 4.0, section 4.6.4);
           a reverse axis yields its nodes nearest first. */
        sxml_ir_atom input = {0};
        sxml_status status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){
                .block = frame->block, .expression = locals->result},
            &input);
        if (status == SXML_STATUS_OK) {
            status = add_document_order(
                state, (atom_at){.node = frame->node, .atom = input},
                &locals->result);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, locals->result);
}

/* A chain, lowered in a loop over its spine: its first operand, then one
   link frame per operator up through the parent links. */
typedef struct chain_locals {
    sxml_ir_atom left;
    /* The link being lowered. */
    sxml_ast_node_index link;
    sxml_ir_expression_index result;
    /* A relative path after "//" (push_path_after_descendants): its first
       step, mapped over start_input instead of lowered as an operand. */
    sxml_ast_node_index start_operand;
    sxml_ir_atom start_input;
} chain_locals;

/* The relative path after "//" (XPath 4.0, section 4.6.3): "//E1/E2" is
   ((//E1)/E2), so its first step E1 is mapped over the descendants and
   each later "/" or "//" applies to the value before it, as in any
   relative path; E2 does not run once per descendant (E2 may give atomic
   items, which no document order merges). A path of one step is that
   step's path MAP. The chain frame lowers the links. */
static sxml_status push_path_after_descendants(sxml_xpath_lowering_machine *machine,
                                               path_map_request request,
                                               sxml_ir_expression_index *expression) {
    sxml_xpath_lowerer *state = machine->state;
    sxml_ast_node_index first = request.right;
    while (node_of(state, first)->kind == SXML_AST_KIND_RELATIVE_PATH_EXPRESSION &&
           find_override(state, first) == NULL) {
        first = child_of(state, first, SXML_AST_FIELD_LEFT);
    }
    if (first.value == request.right.value) {
        return push_path_map(machine, request, expression);
    }
    sxml_xpath_lowering_frame *frame = NULL;
    const sxml_status status = push_part_frame(
        machine,
        (part_frame_request){.procedure = SXML_LOWERING_PROCEDURE_CHAIN,
                             .node = request.right,
                             .block = request.block,
                             .destination = {.expression = expression},
                             .step = 0},
        &frame);
    if (status == SXML_STATUS_OK) {
        chain_locals *locals = frame->locals;
        locals->start_operand = first;
        locals->start_input = request.input;
    }
    return status;
}

/* "/" at the start of a path (XPath 4.0, section 4.6.2):
   fn:root(self::node()) treat as document-node(). */
typedef struct absolute_path_locals {
    sxml_ir_expression_index result;
} absolute_path_locals;

static sxml_status begin_absolute_path(sxml_xpath_lowering_machine *machine,
                                       sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    absolute_path_locals *locals = frame->locals;
    const sxml_ast_node_index node = frame->node;
    sxml_xpath_lowering_block *block = frame->block;
    sxml_function_entry root_entry = {0};
    sxml_status status = find_builtin_function(
        state,
        (builtin_function_request){.node = node,
                                   .local_name =
                                       SXML_BYTE_VIEW_FROM_LITERAL("root"),
                                   .arity = 1},
        &root_entry);
    sxml_ir_atom focus = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_read_focus(state,
                            (sxml_xpath_lowering_focus_read){.block = block,
                                         .node = node,
                                         .part = SXML_XPATH_LOWERING_FOCUS_PART_VALUE},
                            &focus);
    }
    sxml_ir_expression_index self = {0};
    if (status == SXML_STATUS_OK) {
        status = add_step(
            state,
            (step_request){
                .block = block,
                .node = node,
                .origin = focus,
                .axis = SXML_AXIS_SELF,
                .node_test = sxml_builtin_type_identifier(SXML_TYPE_GENERIC_NODE)},
            &self);
    }
    call_argument root_argument = {.is_placeholder = false, .atom = {0}};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = block,
                                                      .expression = self},
            &root_argument.atom);
    }
    sxml_ir_expression_index root = {0};
    if (status == SXML_STATUS_OK) {
        const prepared_call call = {.node = node,
                                    .entry = root_entry,
                                    .arguments = &root_argument,
                                    .argument_count = 1,
                                    .placeholder_count = 0};
        status = emit_call(state,
                           (call_emission){.block = block,
                                           .call = &call,
                                           .coerces_arguments = false},
                           &root);
    }
    sxml_ir_atom root_atom = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = block,
                                                      .expression = root},
            &root_atom);
    }
    /* XPath 4.0, section 4.7.1.1: "fn:root(.) treat as (document-node() |
       jnode())", so the root of a JTree passes too. */
    const sxml_type_identifier root_types[2] = {
        sxml_builtin_type_identifier(SXML_TYPE_DOCUMENT_NODE),
        sxml_builtin_type_identifier(SXML_TYPE_JSON_NODE)};
    sxml_type_identifier root_type = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_type_registry_register_item_type(
            state->type_registry,
            &(sxml_type_description){
                .variety = SXML_TYPE_VARIETY_CHOICE,
                .variety_details = {.member_types = {.type_identifiers = root_types,
                                                     .type_identifier_count = 2}}},
            &root_type);
    }
    sxml_ir_expression_index document = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_TREAT,
                    .type_test = {
                        .value = root_atom,
                        .sequence_type = {.item_type = root_type,
                                          .occurrence = SXML_OCCURRENCE_EXACTLY_ONE}}}},
            &document);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_ast_node_index path = child_of(state, node, SXML_AST_FIELD_PATH);
    if (path.value == 0) {
        return sxml_xpath_lowering_finish_frame(machine, frame, document);
    }
    sxml_ir_atom input = {0};
    status = sxml_xpath_lowerer_bind_expression(
        state,
        (sxml_xpath_lowering_expression_in_block){.block = block,
                                                  .expression = document},
        &input);
    if (status == SXML_STATUS_OK &&
        node_of(state, node)->detail.operator == SXML_AST_OPERATOR_DOUBLE_SLASH) {
        status = add_descendants(
            state,
            (descendant_request){.block = block, .node = node, .input = input},
            &input);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (node_of(state, node)->detail.operator == SXML_AST_OPERATOR_DOUBLE_SLASH) {
        return push_path_after_descendants(
            machine,
            (path_map_request){.node = node, .block = block, .input = input, .right = path},
            &locals->result);
    }
    return push_path_map(machine,
                         (path_map_request){.node = node,
                                            .block = block,
                                            .input = input,
                                            .right = path},
                         &locals->result);
}

static sxml_status continue_absolute_path(sxml_xpath_lowering_machine *machine,
                                          sxml_xpath_lowering_frame *frame) {
    if (frame->step == 0) {
        frame->step = 1;
        return begin_absolute_path(machine, frame);
    }
    const absolute_path_locals *locals = frame->locals;
    return sxml_xpath_lowering_finish_frame(machine, frame, locals->result);
}

/* A lookup "?key" of value (XPath 4.0, section 4.7.3); the frame's node is
   the LOOKUP or UNARY_LOOKUP node. */
typedef struct lookup_locals {
    sxml_ir_atom value;
    sxml_ast_node_index key_node;
    sxml_ir_atom key;
} lookup_locals;

static sxml_status continue_lookup(sxml_xpath_lowering_machine *machine,
                                   sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    lookup_locals *locals = frame->locals;
    if (frame->step == 0) {
        /* "?key" on the context value (XPath 4.0, section 4.7.3.2). */
        frame->step = 1;
        locals->key_node = child_of(state, frame->node, SXML_AST_FIELD_KEY);
        return sxml_xpath_lowerer_read_focus(state,
                          (sxml_xpath_lowering_focus_read){.block = frame->block,
                                       .node = frame->node,
                                       .part = SXML_XPATH_LOWERING_FOCUS_PART_VALUE},
                          &locals->value);
    }
    if (frame->step == 1) {
        frame->step = 2;
        const sxml_ast_node *key_node = node_of(state, locals->key_node);
        if (key_node->kind == SXML_AST_KIND_LOOKUP_WILDCARD) {
            /* "?*": every entry or member (XPath 4.0, section 4.7.3). */
            locals->key = (sxml_ir_atom){.atom_kind = SXML_IR_ATOM_KIND_NONE};
            return SXML_STATUS_OK;
        }
        if (key_node->kind == SXML_AST_KIND_NCNAME) {
            /* An NCName key is the string of that name. */
            return sxml_xpath_lowerer_add_string_constant(
                state,
                sxml_ast_get_text(state->ast, key_node->payload.name.local_name),
                &locals->key);
        }
        return sxml_xpath_lowering_call_atom(
            machine, (sxml_xpath_lowering_atom_call){.node = locals->key_node,
                                                     .block = frame->block,
                                                     .atom = &locals->key});
    }
    sxml_ir_expression_index result = {0};
    sxml_status status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = frame->node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_LOOKUP,
                           .lookup = {.value = locals->value, .key = locals->key}}},
        &result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* ------------------------------------------------------------- Chains */

/* The locals of a link frame start with the atom of its left operand. */
typedef struct link_locals {
    sxml_ir_atom left;
} link_locals;

/* "and" and "or" (XPath 4.0, section 4.12): a CONDITIONAL on the left
   operand's effective boolean value; the right one is evaluated only when
   it decides, as true() or false(). */
typedef struct boolean_link_locals {
    sxml_ir_atom left;
    sxml_ir_expression_index decided;
    /* The right operand is a block of its own. */
    sxml_xpath_lowering_block operand_block;
    sxml_ir_atom value;
} boolean_link_locals;

static sxml_status continue_boolean_link(sxml_xpath_lowering_machine *machine,
                                         sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    boolean_link_locals *locals = frame->locals;
    const bool is_or =
        node_of(state, frame->node)->kind == SXML_AST_KIND_OR_EXPRESSION;
    const sxml_ast_node_index right =
        child_of(state, frame->node, SXML_AST_FIELD_RIGHT);
    if (frame->step == 0) {
        frame->step = 1;
        sxml_status status = add_shared_constant_expression(
            state,
            (shared_constant_at){
                .node = frame->node,
                .which = is_or ? SXML_LOWERING_SHARED_CONSTANT_TRUE
                               : SXML_LOWERING_SHARED_CONSTANT_FALSE},
            &locals->decided);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowering_call_atom(
            machine,
            (sxml_xpath_lowering_atom_call){.node = right,
                                            .block = &locals->operand_block,
                                            .atom = &locals->value});
    }
    sxml_ir_expression_index true_branch = {0};
    sxml_ir_expression_index false_branch = {0};
    sxml_status status = add_shared_constant_expression(
        state,
        (shared_constant_at){.node = right,
                             .which = SXML_LOWERING_SHARED_CONSTANT_TRUE},
        &true_branch);
    if (status == SXML_STATUS_OK) {
        status = add_shared_constant_expression(
            state,
            (shared_constant_at){.node = right,
                                 .which = SXML_LOWERING_SHARED_CONSTANT_FALSE},
            &false_branch);
    }
    sxml_ir_expression_index conditional = {0};
    if (status == SXML_STATUS_OK) {
        status = add_conditional(state,
                                 (conditional_request){.node = right,
                                                       .condition = locals->value,
                                                       .then_branch = true_branch,
                                                       .else_branch = false_branch},
                                 &conditional);
    }
    sxml_ir_expression_index right_value = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state,
            (sxml_xpath_lowering_block_result){.block = locals->operand_block,
                                               .result = conditional},
            &right_value);
    }
    sxml_ir_expression_index result = {0};
    if (status == SXML_STATUS_OK) {
        status = add_conditional(
            state,
            (conditional_request){
                .node = frame->node,
                .condition = locals->left,
                .then_branch = is_or ? locals->decided : right_value,
                .else_branch = is_or ? right_value : locals->decided},
            &result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* "otherwise" (XPath 4.0, section 4.14.2): the left value when it is not
   empty. */
typedef struct otherwise_link_locals {
    sxml_ir_atom left;
    sxml_ir_atom condition;
    sxml_ir_expression_index left_value;
    sxml_ir_expression_index right_value;
} otherwise_link_locals;

static sxml_status continue_otherwise_link(sxml_xpath_lowering_machine *machine,
                                           sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    otherwise_link_locals *locals = frame->locals;
    const sxml_ast_node_index node = frame->node;
    if (frame->step == 0) {
        frame->step = 1;
        sxml_ir_expression_index exists = {0};
        sxml_status status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_INSTANCE_OF,
                    .type_test = {
                        .value = locals->left,
                        .sequence_type = {
                            .item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
                            .occurrence = SXML_OCCURRENCE_ONE_OR_MORE}}}},
            &exists);
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_bind_expression(
                state,
                (sxml_xpath_lowering_expression_in_block){.block = frame->block,
                                                          .expression = exists},
                &locals->condition);
        }
        if (status == SXML_STATUS_OK) {
            status = add_atom_expression(
                state, (atom_at){.node = node, .atom = locals->left},
                &locals->left_value);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowering_call_body(
            machine, child_of(state, node, SXML_AST_FIELD_RIGHT),
            &locals->right_value);
    }
    sxml_ir_expression_index result = {0};
    sxml_status status =
        add_conditional(state,
                        (conditional_request){.node = node,
                                              .condition = locals->condition,
                                              .then_branch = locals->left_value,
                                              .else_branch = locals->right_value},
                        &result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* A binary operator in XPath 1.0 compatibility mode (D197). An
   arithmetic operator's operands become compatible operands (XPath 4.0,
   section 4.9) in place, and is_done stays false; a general comparison
   becomes the compatible comparison (4.11.2), and is_done is true. */
typedef struct compatible_operation_request {
    sxml_ast_node_index node;
    sxml_xpath_lowering_block *block;
    sxml_ir_binary_operator operator;
    sxml_ir_atom *operands[2];
} compatible_operation_request;

typedef struct compatible_operation {
    bool is_done;
    sxml_ir_expression_index result;
} compatible_operation;

/* The name src/xpath_compatibility.c reads for a general comparison
   operator; empty for another operator. */
static sxml_byte_view general_comparison_name(sxml_ir_binary_operator operator) {
    switch ((uint32_t)operator) {
    case SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("eq");
    case SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("ne");
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS:
        return SXML_BYTE_VIEW_FROM_LITERAL("lt");
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("le");
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER:
        return SXML_BYTE_VIEW_FROM_LITERAL("gt");
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL:
        return SXML_BYTE_VIEW_FROM_LITERAL("ge");
    default:
        return (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    }
}

static bool is_arithmetic_operator(sxml_ir_binary_operator operator) {
    return operator == SXML_IR_BINARY_OPERATOR_ADD ||
           operator == SXML_IR_BINARY_OPERATOR_SUBTRACT ||
           operator == SXML_IR_BINARY_OPERATOR_MULTIPLY ||
           operator == SXML_IR_BINARY_OPERATOR_DIVIDE ||
           operator == SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE ||
           operator == SXML_IR_BINARY_OPERATOR_MODULO;
}

/* An arithmetic operand as 4.9 makes it in the mode, bound in block. */
static sxml_status bind_compatible_operand(sxml_xpath_lowerer *state,
                                           const compatible_operation_request *request,
                                           sxml_ir_atom *operand) {
    const sxml_ir_atom value = *operand;
    return bind_compatible_call(
        state,
        &(compatible_call){.node = request->node,
                           .block = request->block,
                           .native_function = &sxml_xpath_compatible_operand_function,
                           .arguments = {.atoms = &value, .atom_count = 1}},
        operand);
}

static sxml_status lower_compatible_operation(sxml_xpath_lowerer *state,
                                              const compatible_operation_request *request,
                                              compatible_operation *operation) {
    sxml_status status = SXML_STATUS_OK;
    if (is_arithmetic_operator(request->operator)) {
        for (size_t side_index = 0; status == SXML_STATUS_OK && side_index < 2; side_index += 1) {
            status = bind_compatible_operand(state, request, request->operands[side_index]);
        }
        return status;
    }
    if (request->operator == SXML_IR_BINARY_OPERATOR_RANGE) {
        /* 4.8.2: the operands are coerced to xs:integer?, so 3.4.1 keeps
           their first items. */
        for (size_t side_index = 0; status == SXML_STATUS_OK && side_index < 2; side_index += 1) {
            const sxml_ir_atom value = *request->operands[side_index];
            status = bind_compatible_call(
                state,
                &(compatible_call){.node = request->node,
                                   .block = request->block,
                                   .native_function = &sxml_xpath_compatible_first_item_function,
                                   .arguments = {.atoms = &value, .atom_count = 1}},
                request->operands[side_index]);
        }
        return status;
    }
    const sxml_byte_view name = general_comparison_name(request->operator);
    if (name.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    sxml_ir_atom arguments[3] = {*request->operands[0], *request->operands[1], {0}};
    status = sxml_xpath_lowerer_add_string_constant(state, name, &arguments[2]);
    sxml_ir_atom_list argument_list = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_atoms(
            state->unit, (sxml_ir_atom_view){.atoms = arguments, .atom_count = 3}, &argument_list);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = request->node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_STATIC_CALL,
                    .static_call = {
                        .target = {.target_kind = SXML_IR_FUNCTION_TARGET_KIND_NATIVE,
                                   .native_function = &sxml_xpath_compatible_comparison_function},
                        .arguments = argument_list,
                        .module_number = state->static_context->ir_module_number}}},
            &operation->result);
    }
    operation->is_done = status == SXML_STATUS_OK;
    return status;
}

/* An operator that is one BINARY expression. */
typedef struct binary_link_locals {
    sxml_ir_atom left;
    sxml_ir_atom right;
} binary_link_locals;

static sxml_status continue_binary_link(sxml_xpath_lowering_machine *machine,
                                        sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    binary_link_locals *locals = frame->locals;
    sxml_ir_binary_operator operator = SXML_IR_BINARY_OPERATOR_ADD;
    if (!binary_operator_of(node_of(state, frame->node)->detail.operator,
                            &operator)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (frame->step == 0) {
        frame->step = 1;
        return sxml_xpath_lowering_call_atom(
            machine,
            (sxml_xpath_lowering_atom_call){
                .node = child_of(state, frame->node, SXML_AST_FIELD_RIGHT),
                .block = frame->block,
                .atom = &locals->right});
    }
    sxml_ir_expression_index result = {0};
    sxml_status status = SXML_STATUS_OK;
    if (state->static_context->has_xpath_1_compatibility_mode) {
        compatible_operation operation = {.is_done = false, .result = {0}};
        status = lower_compatible_operation(
            state,
            &(compatible_operation_request){.node = frame->node,
                                            .block = frame->block,
                                            .operator = operator,
                                            .operands = {&locals->left, &locals->right}},
            &operation);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (operation.is_done) {
            return sxml_xpath_lowering_finish_frame(machine, frame, operation.result);
        }
    }
    sxml_ir_binary binary = {.operator = operator,
                             .left_operand = locals->left,
                             .right_operand = locals->right,
                             .module_number = state->static_context->ir_module_number};
    if (state->language == SXML_LANGUAGE_XSLT &&
        operator >= SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL &&
        operator <= SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL) {
        /* An xs:untypedAtomic compared with an xs:QName is cast with the
           namespaces of the comparison's place (XPath 4.0, 4.8.2): in
           XSLT those of its stylesheet element (5.1.1); XQuery's are the
           module's. */
        status = add_place_namespaces(state, &binary.namespace_bindings);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = frame->node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_BINARY,
                           .binary = binary}},
        &result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* "->" (XPath 4.0, section 4.19): the right operand with the left value as
   the context value, position and size 1. */
typedef struct pipeline_link_locals {
    sxml_ir_atom left;
    sxml_xpath_lowering_focus focus;
    sxml_xpath_lowering_focus *outer_focus;
    sxml_ir_expression_index result;
} pipeline_link_locals;

static sxml_status continue_pipeline_link(sxml_xpath_lowering_machine *machine,
                                          sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    pipeline_link_locals *locals = frame->locals;
    if (frame->step == 0) {
        frame->step = 1;
        locals->focus = (sxml_xpath_lowering_focus){
            .kind = SXML_XPATH_LOWERING_FOCUS_KIND_FIXED,
            .fixed_value = locals->left};
        locals->outer_focus = state->function->focus;
        state->function->focus = &locals->focus;
        return sxml_xpath_lowering_call_expression(
            machine,
            (sxml_xpath_lowering_expression_call){
                .node = child_of(state, frame->node, SXML_AST_FIELD_RIGHT),
                .block = frame->block,
                .is_body = false,
                .destination = {.expression = &locals->result}});
    }
    state->function->focus = locals->outer_focus;
    return sxml_xpath_lowering_finish_frame(machine, frame, locals->result);
}

/* "!" (XPath 4.0, section 4.18): MAP binding each item. */
typedef struct simple_map_link_locals {
    sxml_ir_atom left;
    sxml_xpath_lowering_focused_result body;
} simple_map_link_locals;

static sxml_status continue_simple_map_link(sxml_xpath_lowering_machine *machine,
                                            sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    simple_map_link_locals *locals = frame->locals;
    if (frame->step == 0) {
        frame->step = 1;
        return sxml_xpath_lowering_call_focused_body(
            machine,
            (sxml_xpath_lowering_focused_call){
                .node = child_of(state, frame->node, SXML_AST_FIELD_RIGHT),
                .preset_slots = {{0}, {0}, {0}},
                .result = &locals->body});
    }
    sxml_ir_expression_index result = {0};
    sxml_status status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = frame->node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_MAP,
                           .map = {.input = locals->left,
                                   .focus = locals->body.focus,
                                   .body = locals->body.body,
                                   .flags = 0}}},
        &result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* "=!>" (XPath 4.0, 4.20.2): a MAP over the value calling the target with
   each item first; the other arguments are evaluated once, before it,
   with the outer focus. */
typedef struct arrow_map_locals {
    sxml_ir_atom left;
    sxml_ir_slot item;
    sxml_xpath_lowering_block body_block;
    sxml_ir_expression_index result;
} arrow_map_locals;

/* A static call, prepared in one block and emitted in another. */
typedef struct function_call_request {
    sxml_ast_node_index call_node;
    sxml_xpath_lowering_block *preparation_block;
    sxml_xpath_lowering_block *emission_block;
    /* For "=>" and "=!>": the value or item, first argument. */
    bool has_leading_argument;
    sxml_ir_atom leading_argument;
} function_call_request;

static sxml_status push_function_call(sxml_xpath_lowering_machine *machine,
                                      function_call_request request,
                                      sxml_ir_expression_index *expression);

/* A dynamic call of the atom of function_node (lowered in function_block)
   or of function_item, with the arguments of list lowered in block. */
typedef struct dynamic_call_request {
    sxml_ast_node_index node;
    sxml_xpath_lowering_block *block;
    sxml_ast_node_index function_node;
    sxml_xpath_lowering_block *function_block;
    sxml_ir_atom function_item;
    sxml_ast_node_index list;
    bool has_leading_argument;
    sxml_ir_atom leading_argument;
} dynamic_call_request;

static sxml_status push_dynamic_call(sxml_xpath_lowering_machine *machine,
                                     const dynamic_call_request *request,
                                     sxml_ir_expression_index *expression);

static sxml_status continue_arrow_map(sxml_xpath_lowering_machine *machine,
                                      sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    arrow_map_locals *locals = frame->locals;
    const sxml_ast_node_index target =
        child_of(state, frame->node, SXML_AST_FIELD_TARGET);
    if (frame->step == 0) {
        frame->step = 1;
        sxml_status status = sxml_xpath_lowerer_add_slot(state, &locals->item);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (node_of(state, target)->kind == SXML_AST_KIND_FUNCTION_CALL) {
            return push_function_call(
                machine,
                (function_call_request){.call_node = target,
                                        .preparation_block = frame->block,
                                        .emission_block = &locals->body_block,
                                        .has_leading_argument = true,
                                        .leading_argument = sxml_ir_slot_atom(locals->item)},
                &locals->result);
        }
        /* The arguments are lowered in the body, but with the outer focus:
           the MAP binds only the item slot, not the lowering's focus, and
           the outer focus slots stay bound inside it. */
        return push_dynamic_call(
            machine,
            &(dynamic_call_request){
                .node = target,
                .block = &locals->body_block,
                .function_node = child_of(state, target, SXML_AST_FIELD_FUNCTION),
                .function_block = frame->block,
                .list = child_of(state, target, SXML_AST_FIELD_ARGUMENTS),
                .has_leading_argument = true,
                .leading_argument = sxml_ir_slot_atom(locals->item)},
            &locals->result);
    }
    sxml_ir_expression_index body = {0};
    sxml_status status = sxml_xpath_lowerer_finish_block(
        state,
        (sxml_xpath_lowering_block_result){.block = locals->body_block,
                                           .result = locals->result},
        &body);
    sxml_ir_expression_index result = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = frame->node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_MAP,
                               .map = {.input = locals->left,
                                       .focus = {.context_value = locals->item},
                                       .body = body,
                                       .flags = 0}}},
            &result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/*
 * "A but with B" (XPath 4.0, section 4.15.4): A coerced to record(*) and B
 * to map(*), then the internal row sxml_but_with_function, which puts B's
 * entries over A and coerces the result to A's record type
 * (src/function_library_map.c).
 */
typedef struct but_with_link_locals {
    sxml_ir_atom left;
    sxml_ir_atom right;
} but_with_link_locals;

static sxml_status continue_but_with_link(sxml_xpath_lowering_machine *machine,
                                          sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    but_with_link_locals *locals = frame->locals;
    if (frame->step == 0) {
        frame->step = 1;
        return sxml_xpath_lowering_call_atom(
            machine,
            (sxml_xpath_lowering_atom_call){
                .node = child_of(state, frame->node, SXML_AST_FIELD_RIGHT),
                .block = frame->block,
                .atom = &locals->right});
    }
    sxml_ir_atom operands[2] = {{0}, {0}};
    sxml_status status = sxml_xpath_lowerer_coerce_atom(
        state,
        (sxml_xpath_lowering_coercion_request){
            .block = frame->block,
            .node = frame->node,
            .value = locals->left,
            .sequence_type = {.item_type =
                                  sxml_builtin_type_identifier(SXML_TYPE_RECORD),
                              .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
            .role = SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT},
        &operands[0]);
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_coerce_atom(
            state,
            (sxml_xpath_lowering_coercion_request){
                .block = frame->block,
                .node = frame->node,
                .value = locals->right,
                .sequence_type = {.item_type =
                                      sxml_builtin_type_identifier(SXML_TYPE_MAP),
                                  .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
                .role = SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT},
            &operands[1]);
    }
    sxml_ir_atom_list operand_list = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_atoms(
            state->unit, (sxml_ir_atom_view){.atoms = operands, .atom_count = 2},
            &operand_list);
    }
    sxml_ir_expression_index result = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = frame->node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_STATIC_CALL,
                               .static_call = {.target = {.target_kind =
                                                              SXML_IR_FUNCTION_TARGET_KIND_NATIVE,
                                                          .native_function =
                                                              &sxml_but_with_function},
                                               .arguments = operand_list}}},
            &result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* "M =?> N(X, ...)" (XPath 4.0, section 4.15.5): for $map as map(*) in M
   return $map?N($map, X, ...), a MAP whose body looks the method up and
   calls it with the map first; the arguments are lowered in the body with
   the outer focus, as for "=!>". */
typedef struct method_call_link_locals {
    sxml_ir_atom left;
    sxml_ir_slot item;
    sxml_xpath_lowering_block body_block;
    sxml_ir_expression_index result;
} method_call_link_locals;

static sxml_status begin_method_call(sxml_xpath_lowering_machine *machine,
                                     sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    method_call_link_locals *locals = frame->locals;
    const sxml_ast_node_index list =
        child_of(state, frame->node, SXML_AST_FIELD_ARGUMENTS);
    for (sxml_ast_node_index argument =
             child_of(state, list, SXML_AST_FIELD_ARGUMENT);
         argument.value != 0; argument = next_of(state, argument)) {
        if (node_of(state, argument)->kind == SXML_AST_KIND_ARGUMENT_PLACEHOLDER) {
            return sxml_xpath_lowerer_report_static_error(
                state, argument,
                SXML_BYTE_VIEW_FROM_LITERAL(
                    "XPST0003 a method call cannot have an argument "
                    "placeholder"));
        }
    }
    sxml_status status = sxml_xpath_lowerer_add_slot(state, &locals->item);
    sxml_ir_atom map = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_coerce_atom(
            state,
            (sxml_xpath_lowering_coercion_request){
                .block = &locals->body_block,
                .node = frame->node,
                .value = sxml_ir_slot_atom(locals->item),
                .sequence_type = {.item_type =
                                      sxml_builtin_type_identifier(SXML_TYPE_MAP),
                                  .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
                .role = SXML_IR_COERCION_ROLE_VARIABLE},
            &map);
    }
    sxml_ir_atom key = {0};
    if (status == SXML_STATUS_OK) {
        const sxml_ast_node *name =
            node_of(state, child_of(state, frame->node, SXML_AST_FIELD_NAME));
        status = sxml_xpath_lowerer_add_string_constant(
            state, sxml_ast_get_text(state->ast, name->payload.name.local_name),
            &key);
    }
    sxml_ir_atom method = {0};
    if (status == SXML_STATUS_OK) {
        status = bind_new_expression(
            state,
            (expression_in_block){
                .block = &locals->body_block,
                .node = frame->node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_LOOKUP,
                               .lookup = {.value = map, .key = key}}},
            &method);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return push_dynamic_call(machine,
                             &(dynamic_call_request){
                                 .node = frame->node,
                                 .block = &locals->body_block,
                                 .function_node = {.value = 0},
                                 .function_block = NULL,
                                 .function_item = method,
                                 .list = list,
                                 .has_leading_argument = true,
                                 .leading_argument = map},
                             &locals->result);
}

static sxml_status continue_method_call_link(sxml_xpath_lowering_machine *machine,
                                             sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    method_call_link_locals *locals = frame->locals;
    if (frame->step == 0) {
        frame->step = 1;
        return begin_method_call(machine, frame);
    }
    sxml_ir_expression_index body = {0};
    sxml_status status = sxml_xpath_lowerer_finish_block(
        state,
        (sxml_xpath_lowering_block_result){.block = locals->body_block,
                                           .result = locals->result},
        &body);
    sxml_ir_expression_index result = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = frame->node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_MAP,
                               .map = {.input = locals->left,
                                       .focus = {.context_value = locals->item},
                                       .body = body,
                                       .flags = 0}}},
            &result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}


/* Pushes the frame of a link whose locals start with link_locals. */
typedef struct link_frame_request {
    lowering_procedure procedure;
} link_frame_request;

static sxml_status push_link_frame(sxml_xpath_lowering_machine *machine,
                                   sxml_xpath_lowering_frame *chain,
                                   link_frame_request request) {
    chain_locals *locals = chain->locals;
    sxml_xpath_lowering_frame *frame = NULL;
    sxml_status status = push_part_frame(
        machine,
        (part_frame_request){.procedure = request.procedure,
                             .node = locals->link,
                             .block = chain->block,
                             .destination = {.expression = &locals->result},
                             .step = 0},
        &frame);
    if (status == SXML_STATUS_OK) {
        link_locals *link = frame->locals;
        link->left = locals->left;
    }
    return status;
}

/* "=>" and "=!>" (XPath 4.0, 4.20). */
static sxml_status begin_arrow(sxml_xpath_lowering_machine *machine,
                               sxml_xpath_lowering_frame *chain) {
    sxml_xpath_lowerer *state = machine->state;
    chain_locals *locals = chain->locals;
    const sxml_ast_node_index node = locals->link;
    const sxml_ast_node_index target = child_of(state, node, SXML_AST_FIELD_TARGET);
    if (node_of(state, node)->detail.operator == SXML_AST_OPERATOR_MAPPING_ARROW) {
        return push_link_frame(
            machine, chain,
            (link_frame_request){.procedure = SXML_LOWERING_PROCEDURE_ARROW_MAP});
    }
    /* "=>": the value is the first argument (XPath 4.0, 4.20.1). */
    if (node_of(state, target)->kind == SXML_AST_KIND_FUNCTION_CALL) {
        return push_function_call(
            machine,
            (function_call_request){.call_node = target,
                                    .preparation_block = chain->block,
                                    .emission_block = chain->block,
                                    .has_leading_argument = true,
                                    .leading_argument = locals->left},
            &locals->result);
    }
    return push_dynamic_call(
        machine,
        &(dynamic_call_request){
            .node = target,
            .block = chain->block,
            .function_node = child_of(state, target, SXML_AST_FIELD_FUNCTION),
            .function_block = chain->block,
            .list = child_of(state, target, SXML_AST_FIELD_ARGUMENTS),
            .has_leading_argument = true,
            .leading_argument = locals->left},
        &locals->result);
}

/* Starts lowering the chain's current link, applied to its left atom. */
static sxml_status begin_chain_link(sxml_xpath_lowering_machine *machine,
                                    sxml_xpath_lowering_frame *chain) {
    sxml_xpath_lowerer *state = machine->state;
    chain_locals *locals = chain->locals;
    const sxml_ast_node_index node = locals->link;
    switch ((uint32_t)node_of(state, node)->kind) {
    case SXML_AST_KIND_OR_EXPRESSION:
    case SXML_AST_KIND_AND_EXPRESSION:
        return push_link_frame(
            machine, chain,
            (link_frame_request){.procedure = SXML_LOWERING_PROCEDURE_BOOLEAN_LINK});
    case SXML_AST_KIND_OTHERWISE_EXPRESSION:
        return push_link_frame(
            machine, chain,
            (link_frame_request){.procedure = SXML_LOWERING_PROCEDURE_OTHERWISE_LINK});
    case SXML_AST_KIND_COMPARISON_EXPRESSION:
    case SXML_AST_KIND_STRING_CONCATENATION_EXPRESSION:
    case SXML_AST_KIND_RANGE_EXPRESSION:
    case SXML_AST_KIND_ADDITIVE_EXPRESSION:
    case SXML_AST_KIND_MULTIPLICATIVE_EXPRESSION:
    case SXML_AST_KIND_UNION_EXPRESSION:
    case SXML_AST_KIND_INTERSECT_EXCEPT_EXPRESSION:
        return push_link_frame(
            machine, chain,
            (link_frame_request){.procedure = SXML_LOWERING_PROCEDURE_BINARY_LINK});
    case SXML_AST_KIND_PIPELINE_EXPRESSION:
        return push_link_frame(
            machine, chain,
            (link_frame_request){.procedure = SXML_LOWERING_PROCEDURE_PIPELINE_LINK});
    case SXML_AST_KIND_SIMPLE_MAP_EXPRESSION:
        return push_link_frame(
            machine, chain,
            (link_frame_request){.procedure = SXML_LOWERING_PROCEDURE_SIMPLE_MAP_LINK});
    case SXML_AST_KIND_RELATIVE_PATH_EXPRESSION: {
        /* "/" and "//" between two operands (XPath 4.0, section 4.6.3). */
        sxml_ir_atom input = locals->left;
        if (node_of(state, node)->detail.operator ==
            SXML_AST_OPERATOR_DOUBLE_SLASH) {
            const sxml_status status = add_descendants(
                state,
                (descendant_request){
                    .block = chain->block, .node = node, .input = input},
                &input);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        return push_path_map(
            machine,
            (path_map_request){.node = node,
                               .block = chain->block,
                               .input = input,
                               .right = child_of(state, node, SXML_AST_FIELD_RIGHT)},
            &locals->result);
    }
    case SXML_AST_KIND_FILTER_EXPRESSION:
        return push_filter(
            machine,
            (filter_request){
                .node = node,
                .input = locals->left,
                .predicate = child_of(state, node, SXML_AST_FIELD_PREDICATE)},
            &locals->result);
    case SXML_AST_KIND_LOOKUP_EXPRESSION: {
        sxml_xpath_lowering_frame *frame = NULL;
        sxml_status status = push_part_frame(
            machine,
            (part_frame_request){.procedure = SXML_LOWERING_PROCEDURE_LOOKUP,
                                 .node = node,
                                 .block = chain->block,
                                 .destination = {.expression = &locals->result},
                                 .step = 1},
            &frame);
        if (status == SXML_STATUS_OK) {
            lookup_locals *lookup = frame->locals;
            lookup->value = locals->left;
            lookup->key_node = child_of(
                state, child_of(state, node, SXML_AST_FIELD_LOOKUP),
                SXML_AST_FIELD_KEY);
        }
        return status;
    }
    case SXML_AST_KIND_DYNAMIC_FUNCTION_CALL:
        return push_dynamic_call(
            machine,
            &(dynamic_call_request){
                .node = node,
                .block = chain->block,
                .function_item = locals->left,
                .list = child_of(state, node, SXML_AST_FIELD_ARGUMENTS),
                .has_leading_argument = false},
            &locals->result);
    case SXML_AST_KIND_ARROW_EXPRESSION:
        return begin_arrow(machine, chain);
    case SXML_AST_KIND_BUT_WITH_EXPRESSION:
        return push_link_frame(
            machine, chain,
            (link_frame_request){.procedure = SXML_LOWERING_PROCEDURE_BUT_WITH_LINK});
    case SXML_AST_KIND_METHOD_CALL:
        return push_link_frame(
            machine, chain,
            (link_frame_request){.procedure = SXML_LOWERING_PROCEDURE_METHOD_CALL_LINK});
    default:
        return SXML_STATUS_INVALID_ARGUMENT;
    }
}

static sxml_status continue_chain(sxml_xpath_lowering_machine *machine,
                                  sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    chain_locals *locals = frame->locals;
    switch (frame->step) {
    case 0: {
        if (locals->start_operand.value != 0) {
            /* The first step over the descendants (begin_absolute_path),
               then the links above it. */
            frame->step = 3;
            locals->link = node_of(state, locals->start_operand)->parent;
            return push_path_map(machine,
                                 (path_map_request){.node = locals->start_operand,
                                                    .block = frame->block,
                                                    .input = locals->start_input,
                                                    .right = locals->start_operand},
                                 &locals->result);
        }
        sxml_ast_node_index bottom = frame->node;
        sxml_ast_field field = chain_field(node_of(state, bottom)->kind);
        while (field != SXML_AST_FIELD_NONE) {
            bottom = child_of(state, bottom, field);
            /* An overridden operand is lowered as one (its override). */
            field = find_override(state, bottom) != NULL
                        ? SXML_AST_FIELD_NONE
                        : chain_field(node_of(state, bottom)->kind);
        }
        frame->step = 1;
        locals->link = node_of(state, bottom)->parent;
        return sxml_xpath_lowering_call_atom(
            machine, (sxml_xpath_lowering_atom_call){.node = bottom,
                                                     .block = frame->block,
                                                     .atom = &locals->left});
    }
    case 1:
        frame->step = 2;
        return begin_chain_link(machine, frame);
    case 3:
        frame->step = 1;
        return sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = frame->block,
                                  .expression = locals->result},
            &locals->left);
    default:
        if (locals->link.value == frame->node.value) {
            return sxml_xpath_lowering_finish_frame(machine, frame, locals->result);
        }
        frame->step = 1;
        locals->link = node_of(state, locals->link)->parent;
        return sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = frame->block,
                                  .expression = locals->result},
            &locals->left);
    }
}

/* -------------------------------------------------------------- Calls */

/* A static function call (XPath 4.0, section 4.5.1): resolved, its
   arguments lowered to atoms in the preparation block one per step, then
   emitted in the emission block. */
typedef struct function_call_locals {
    function_call_request request;
    sxml_ast_node_index list;
    sxml_function_entry entry;
    size_t arity;
    size_t positional_count;
    size_t placeholder_count;
    /* The next argument and the position of the next positional one. */
    sxml_ast_node_index argument;
    size_t position;
    /* arity of each (owned memory 0 and 1). */
    call_argument *arguments;
    bool *is_supplied;
    /* fn:current-merge-group($source): a dynamic call of the merge's
       function item (the first argument) with $source (below). */
    bool calls_merge_sources;
    /* The name the call resolves to. */
    sxml_name_identifier function_name;
} function_call_locals;

static sxml_status push_function_call(sxml_xpath_lowering_machine *machine,
                                      function_call_request request,
                                      sxml_ir_expression_index *expression) {
    sxml_xpath_lowering_frame *frame = NULL;
    sxml_status status = push_part_frame(
        machine,
        (part_frame_request){.procedure = SXML_LOWERING_PROCEDURE_FUNCTION_CALL,
                             .node = request.call_node,
                             .block = request.preparation_block,
                             .destination = {.expression = expression},
                             .step = 1},
        &frame);
    if (status == SXML_STATUS_OK) {
        function_call_locals *locals = frame->locals;
        locals->request = request;
    }
    return status;
}

/* XSLT 4.0, 3.8.1: with XSLT 1.0 behaviour, a call of a function outside
   the standard function namespace that has no implementation is bound to
   a fallback error function, which raises XTDE1425 when evaluated
   (24.1.2), not XPST0017 (D197). */
static bool is_fallback_error_call(const sxml_xpath_lowerer *state,
                                   sxml_ast_node_index name_node) {
    if (!state->static_context->has_xpath_1_compatibility_mode ||
        state->language != SXML_LANGUAGE_XSLT) {
        return false;
    }
    sxml_xpath_resolved_name resolved = {0};
    return sxml_xpath_resolve_name(
               &(sxml_xpath_name_request){.ast = state->ast,
                                          .name_node = name_node,
                                          .name_role = SXML_XPATH_NAME_ROLE_FUNCTION,
                                          .static_context = state->static_context,
                                          .error_record = NULL},
               &resolved) == SXML_STATUS_OK &&
           resolved.namespace_uri.index !=
               sxml_well_known_namespace_identifier(SXML_NAMESPACE_FUNCTIONS).index;
}

/* The function of a call and its arity, keyword arguments checked, the
   arguments allocated (prepare_call up to its arguments). */
static sxml_status begin_function_call(sxml_xpath_lowering_machine *machine,
                                       sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    function_call_locals *locals = frame->locals;
    const sxml_ast_node_index call_node = frame->node;
    const sxml_ast_node_index list =
        child_of(state, call_node, SXML_AST_FIELD_ARGUMENTS);
    size_t positional_count = locals->request.has_leading_argument ? 1U : 0U;
    size_t keyword_count = 0;
    for (sxml_ast_node_index argument =
             child_of(state, list, SXML_AST_FIELD_ARGUMENT);
         argument.value != 0; argument = next_of(state, argument)) {
        if (node_of(state, argument)->kind == SXML_AST_KIND_KEYWORD_ARGUMENT) {
            keyword_count += 1;
        } else {
            positional_count += 1;
        }
    }
    sxml_name_identifier name = {0};
    sxml_status status = resolve_function_name(
        state, child_of(state, call_node, SXML_AST_FIELD_NAME), &name);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    size_t arity = positional_count + keyword_count;
    const context_function *context =
        arity <= 1 ? find_context_function(state, child_of(state, call_node, SXML_AST_FIELD_NAME))
                   : NULL;
    if (context != NULL && arity == 0) {
        sxml_ir_expression_index value = {0};
        status = lower_context_function(
            state, (context_call){.node = frame->node, .function = context}, &value);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowering_finish_frame(machine, frame, value);
    }
    if (arity == 0 && is_current_output_uri(state, child_of(state, call_node, SXML_AST_FIELD_NAME)) &&
        sxml_xpath_lowerer_is_output_uri_cleared(state)) {
        sxml_ir_expression_index empty = {0};
        status = sxml_xpath_lowerer_add_empty_sequence(state, frame->node, &empty);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowering_finish_frame(machine, frame, empty);
    }
    if (arity == 0 && is_current_output_uri(state, child_of(state, call_node, SXML_AST_FIELD_NAME))) {
        sxml_xpath_lowering_block block = {.first = {0}, .open_let = {0}};
        sxml_ir_atom value = {0};
        status = bind_output_uri_value(state,
                                       (output_uri_value){.node = call_node,
                                                          .name = name,
                                                          .block = &block},
                                       &value);
        sxml_ir_expression_index result = {0};
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_add_expression(
                state,
                (sxml_xpath_lowering_expression_to_add){
                    .node = call_node,
                    .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_ATOM,
                                   .atom = value}},
                &result);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_finish_block(
                state, (sxml_xpath_lowering_block_result){.block = block, .result = result},
                &result);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowering_finish_frame(machine, frame, result);
    }
    sxml_function_entry entry = {0};
    sxml_ir_atom merge_sources = {0};
    if (context != NULL && keyword_count == 0 && !locals->request.has_leading_argument &&
        strcmp(context->local_name, "current-merge-group") == 0) {
        /* current-merge-group($source): the function item of the merge
           called with $source (src/xslt_lower_group.c, 15.5.1); the
           arguments are lowered as map:get's. */
        if (!find_context_value(state, &merge_sources_function, &merge_sources)) {
            sxml_ir_expression_index value = {0};
            status = sxml_xpath_lowerer_add_expression(
                state,
                (sxml_xpath_lowering_expression_to_add){
                    .node = frame->node, .expression = absent_context_raise(&merge_sources_function)},
                &value);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            return sxml_xpath_lowering_finish_frame(machine, frame, value);
        }
        locals->request.has_leading_argument = true;
        locals->request.leading_argument = merge_sources;
        locals->calls_merge_sources = true;
        positional_count += 1;
        arity = 2;
        status = find_builtin_function(
            state,
            (builtin_function_request){.node = call_node,
                                       .function_namespace = SXML_NAMESPACE_MAP_FUNCTIONS,
                                       .local_name = SXML_BYTE_VIEW_FROM_LITERAL("get"),
                                       .arity = 2},
            &entry);
    } else {
        locals->function_name = name;
        status = find_function(
            state, (function_lookup){.function_name = name, .arity = arity}, &entry);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE &&
        is_fallback_error_call(state, child_of(state, call_node, SXML_AST_FIELD_NAME))) {
        sxml_ir_expression_index raise = {0};
        status = sxml_xpath_lowerer_add_raise(
            state,
            (sxml_xpath_lowering_raise_request){
                .node = call_node,
                .error_status = SXML_STATUS_DYNAMIC_ERROR,
                .code_local_name = SXML_BYTE_VIEW_FROM_LITERAL("XTDE1425"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "an extension function without an implementation is called with XSLT 1.0 "
                    "behaviour (XSLT 4.0, 3.8.1 and 24.1.2)")},
            &raise);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowering_finish_frame(machine, frame, raise);
    }
    if (entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE) {
        /* XPath 4.0, section 4.5.1.1: the name and arity must match a
           statically known function definition. */
        return sxml_xpath_lowerer_report_static_error(
            state, call_node,
            SXML_BYTE_VIEW_FROM_LITERAL(
                "XPST0017 no function with this name and arity is known"));
    }
    /* Keyword arguments (XPath 4.0, section 4.5.1.1) name parameters after
       the positional ones; the arity is the last one named. */
    size_t needed_arity = positional_count;
    for (sxml_ast_node_index argument =
             child_of(state, list, SXML_AST_FIELD_ARGUMENT);
         argument.value != 0; argument = next_of(state, argument)) {
        if (node_of(state, argument)->kind != SXML_AST_KIND_KEYWORD_ARGUMENT) {
            continue;
        }
        const size_t parameter_index = find_parameter(
            &entry,
            sxml_ast_get_text(
                state->ast,
                node_of(state, child_of(state, argument, SXML_AST_FIELD_NAME))
                    ->payload.name.local_name));
        if (parameter_index == SIZE_MAX || parameter_index < positional_count) {
            return sxml_xpath_lowerer_report_static_error(
                state, argument,
                SXML_BYTE_VIEW_FROM_LITERAL(
                    "XPST0017 a keyword argument names no parameter after the "
                    "positional arguments"));
        }
        if (parameter_index + 1 > needed_arity) {
            needed_arity = parameter_index + 1;
        }
    }
    /* A parameter whose default is the context value, left out, is
       supplied by the caller (F&O 4.0, section 1.5), as is a declared
       function's default expression (XQuery 4.0, 5.18.3), so such a call
       goes to the full arity. */
    while (needed_arity < entry.parameters.function_parameter_count &&
           (entry.parameters.function_parameters[needed_arity].parameter_default ==
                SXML_PARAMETER_DEFAULT_CONTEXT_VALUE ||
            entry.parameters.function_parameters[needed_arity].parameter_default ==
                SXML_PARAMETER_DEFAULT_EXPRESSION ||
            entry.parameters.function_parameters[needed_arity].parameter_default ==
                SXML_PARAMETER_DEFAULT_CURRENT_ITEM ||
            entry.parameters.function_parameters[needed_arity].parameter_default ==
                SXML_PARAMETER_DEFAULT_CONTEXT_VARIABLE)) {
        needed_arity += 1;
    }
    if (needed_arity != arity &&
        entry.parameter_types.sequence_type_count >= needed_arity) {
        /* The entry takes the supplied parameters itself (D149). */
        arity = needed_arity;
    } else if (needed_arity != arity) {
        arity = needed_arity;
        status = find_function(
            state, (function_lookup){.function_name = name, .arity = arity},
            &entry);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (entry.entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE) {
            return sxml_xpath_lowerer_report_static_error(
                state, call_node,
                SXML_BYTE_VIEW_FROM_LITERAL(
                    "XPST0017 no function with this name and arity is known"));
        }
    }
    const size_t element_count = arity == 0 ? 1 : arity;
    status = sxml_xpath_lowering_allocate_owned(
        machine, frame,
        (sxml_xpath_lowering_owned_request){.memory_index = 0,
                        .scratch = {.element_count = element_count,
                                    .element_size = sizeof(call_argument),
                                    .element_alignment = alignof(call_argument)}});
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowering_allocate_owned(
            machine, frame,
            (sxml_xpath_lowering_owned_request){.memory_index = 1,
                            .scratch = {.element_count = element_count,
                                        .element_size = sizeof(bool),
                                        .element_alignment = alignof(bool)}});
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    locals->arguments = frame->owned_memory[0];
    locals->is_supplied = frame->owned_memory[1];
    memset(locals->is_supplied, 0, element_count * sizeof(bool));
    memset(locals->arguments, 0, element_count * sizeof(call_argument));
    locals->list = list;
    locals->entry = entry;
    locals->arity = arity;
    locals->positional_count = positional_count;
    if (locals->request.has_leading_argument) {
        locals->arguments[0] = (call_argument){
            .is_placeholder = false, .atom = locals->request.leading_argument};
        locals->is_supplied[0] = true;
        locals->position = 1;
    }
    locals->argument = child_of(state, list, SXML_AST_FIELD_ARGUMENT);
    return SXML_STATUS_OK;
}

/* Lowers the next argument that is not a placeholder; false when none is
   left. */
static bool next_call_argument(sxml_xpath_lowering_machine *machine,
                               sxml_xpath_lowering_frame *frame,
                               sxml_status *status) {
    sxml_xpath_lowerer *state = machine->state;
    function_call_locals *locals = frame->locals;
    while (locals->argument.value != 0) {
        const sxml_ast_node_index argument = locals->argument;
        locals->argument = next_of(state, argument);
        size_t target = locals->position;
        sxml_ast_node_index value = argument;
        if (node_of(state, argument)->kind == SXML_AST_KIND_KEYWORD_ARGUMENT) {
            target = find_parameter(
                &locals->entry,
                sxml_ast_get_text(
                    state->ast,
                    node_of(state, child_of(state, argument, SXML_AST_FIELD_NAME))
                        ->payload.name.local_name));
            value = child_of(state, argument, SXML_AST_FIELD_VALUE);
            if (target >= locals->arity || locals->is_supplied[target]) {
                *status = sxml_xpath_lowerer_report_static_error(
                    state, argument,
                    SXML_BYTE_VIEW_FROM_LITERAL(
                        "XPST0017 a parameter is given two arguments"));
                return true;
            }
        } else {
            locals->position += 1;
        }
        locals->is_supplied[target] = true;
        if (node_of(state, value)->kind == SXML_AST_KIND_ARGUMENT_PLACEHOLDER) {
            locals->arguments[target].is_placeholder = true;
            locals->placeholder_count += 1;
            locals->arguments[target].placeholder_number = (uint32_t)locals->placeholder_count;
            continue;
        }
        *status = sxml_xpath_lowering_call_atom(machine,
                            (sxml_xpath_lowering_atom_call){.node = value,
                                        .block = locals->request.preparation_block,
                                        .atom = &locals->arguments[target].atom});
        return true;
    }
    return false;
}

/* After the arguments: the parameters left out, then the call. */
static sxml_status finish_function_call(sxml_xpath_lowering_machine *machine,
                                        sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    function_call_locals *locals = frame->locals;
    const sxml_ast_node_index call_node = frame->node;
    const sxml_function_entry *entry = &locals->entry;
    sxml_status status = SXML_STATUS_OK;
    if (state->static_context->has_xpath_1_compatibility_mode && locals->placeholder_count == 0) {
        status = convert_compatible_arguments(
            state, &(compatible_arguments){.node = call_node,
                                           .block = locals->request.preparation_block,
                                           .entry = entry,
                                           .arguments = locals->arguments,
                                           .is_supplied = locals->is_supplied,
                                           .arity = locals->arity});
    }
    for (size_t argument_index = 0;
         status == SXML_STATUS_OK && argument_index < locals->arity;
         argument_index += 1) {
        if (locals->is_supplied[argument_index]) {
            continue;
        }
        const sxml_parameter_default parameter_default =
            argument_index < entry->parameters.function_parameter_count
                ? entry->parameters.function_parameters[argument_index]
                      .parameter_default
                : SXML_PARAMETER_DEFAULT_REQUIRED;
        if (parameter_default == SXML_PARAMETER_DEFAULT_EXPRESSION) {
            status = sxml_xpath_lowerer_call_default_function(
                state,
                (sxml_xpath_lowering_default_call){
                    .block = locals->request.preparation_block,
                    .node = call_node,
                    .default_function_number = entry->parameters.function_parameters[argument_index]
                                                   .default_function_number},
                &locals->arguments[argument_index].atom);
        } else if (parameter_default == SXML_PARAMETER_DEFAULT_CONTEXT_VARIABLE) {
            status = read_context_variable(
                state,
                (context_variable_read){
                    .parameter_name =
                        entry->parameters.function_parameters[argument_index].parameter_name,
                    .block = locals->request.preparation_block,
                    .node = call_node},
                &locals->arguments[argument_index].atom);
        } else if (parameter_default == SXML_PARAMETER_DEFAULT_CONTEXT_VALUE &&
                   state->function->focus->kind == SXML_XPATH_LOWERING_FOCUS_KIND_ABSENT &&
                   entry->parameters.function_parameters[argument_index]
                           .absent_focus_error_code.byte_count > 0) {
            /* A code of the function's own for an absent focus (XSLT 4.0,
               20.2.2). */
            sxml_ir_expression_index raise = {0};
            status = sxml_xpath_lowerer_add_raise(
                state, (sxml_xpath_lowering_raise_request){
                           .node = call_node,
                           .error_status = SXML_STATUS_DYNAMIC_ERROR,
                           .code_local_name = entry->parameters.function_parameters[argument_index]
                                                  .absent_focus_error_code,
                           .description = SXML_BYTE_VIEW_FROM_LITERAL(
                               "the function reads the context node where the focus is absent")},
                &raise);
            if (status == SXML_STATUS_OK) {
                status = sxml_xpath_lowerer_bind_expression(
                    state,
                    (sxml_xpath_lowering_expression_in_block){
                        .block = locals->request.preparation_block, .expression = raise},
                    &locals->arguments[argument_index].atom);
            }
        } else if (parameter_default == SXML_PARAMETER_DEFAULT_CONTEXT_VALUE) {
            status = read_context_default(
                state,
                (context_default){
                    .block = locals->request.preparation_block,
                    .node = call_node,
                    .parameter = &entry->parameters.function_parameters[argument_index]},
                &locals->arguments[argument_index].atom);
        } else if (parameter_default == SXML_PARAMETER_DEFAULT_CURRENT_ITEM) {
            status = sxml_xpath_lowerer_read_focus(
                state,
                (sxml_xpath_lowering_focus_read){
                    .block = locals->request.preparation_block,
                    .node = call_node,
                    .part = SXML_XPATH_LOWERING_FOCUS_PART_CURRENT_ITEM},
                &locals->arguments[argument_index].atom);
        } else if (parameter_default == SXML_PARAMETER_DEFAULT_REQUIRED) {
            status = sxml_xpath_lowerer_report_static_error(
                state, call_node,
                SXML_BYTE_VIEW_FROM_LITERAL(
                    "XPST0017 a required parameter has no argument"));
        } else if (argument_index < entry->parameter_types.sequence_type_count &&
                   ((unsigned)entry->parameter_types.sequence_types[argument_index]
                        .occurrence &
                    (unsigned)SXML_OCCURRENCE_ZERO) != 0) {
            /* A parameter left out before a keyword argument, whose
               default the body supplies: the empty sequence. Every such
               default in F&O 4.0 is "()" or marked (:default-on-empty:)
               (section 1.5), so () has the default's effect; the
               exception, $timezone of the adjust-*-to-timezone functions,
               is a last parameter, never left out before another. */
            sxml_ir_expression_index empty = {0};
            status = sxml_xpath_lowerer_add_empty_sequence(state, call_node, &empty);
            if (status == SXML_STATUS_OK) {
                status = sxml_xpath_lowerer_bind_expression(
                    state,
                    (sxml_xpath_lowering_expression_in_block){
                        .block = locals->request.preparation_block,
                        .expression = empty},
                    &locals->arguments[argument_index].atom);
            }
        } else {
            status = sxml_xpath_lowerer_report_unsupported(
                state, call_node,
                SXML_BYTE_VIEW_FROM_LITERAL(
                    "a keyword argument after an omitted parameter whose "
                    "default "
                    "the function supplies and whose type does not allow ()"));
        }
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const prepared_call call = {.node = call_node,
                                .entry = locals->entry,
                                .function_name = locals->function_name,
                                .arguments = locals->arguments,
                                .argument_count = locals->arity,
                                .placeholder_count = locals->placeholder_count};
    sxml_xpath_lowering_block *block = locals->request.emission_block;
    sxml_ir_expression_index result = {0};
    const uint32_t properties = native_properties(&call.entry);
    if (locals->calls_merge_sources && call.argument_count == 2 &&
        call.placeholder_count == 0) {
        sxml_ir_atom_list source = {0};
        status = sxml_ir_unit_add_atoms(
            state->unit,
            (sxml_ir_atom_view){.atoms = &call.arguments[1].atom, .atom_count = 1}, &source);
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_add_expression(
                state,
                (sxml_xpath_lowering_expression_to_add){
                    .node = call.node,
                    .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL,
                                   .dynamic_call = {.function_item = call.arguments[0].atom,
                                                    .arguments = source}}},
                &result);
        }
    } else if ((properties & (SXML_NATIVE_FUNCTION_READS_CONTEXT_POSITION |
                       SXML_NATIVE_FUNCTION_READS_CONTEXT_SIZE)) != 0 &&
        call.argument_count == 0) {
        /* fn:position() and fn:last() read the focus (XPath 4.0, section
           2.2.2). */
        sxml_ir_atom atom = {0};
        status = sxml_xpath_lowerer_read_focus(
            state,
            (sxml_xpath_lowering_focus_read){
                .block = block,
                .node = call.node,
                .part = (properties & SXML_NATIVE_FUNCTION_READS_CONTEXT_POSITION) != 0
                            ? SXML_XPATH_LOWERING_FOCUS_PART_POSITION
                            : SXML_XPATH_LOWERING_FOCUS_PART_SIZE},
            &atom);
        if (status == SXML_STATUS_OK) {
            status = add_atom_expression(
                state, (atom_at){.node = call.node, .atom = atom}, &result);
        }
    } else {
        status = emit_prepared_call(state,
                                    (call_emission){.block = block,
                                                    .call = &call,
                                                    .coerces_arguments = true},
                                    &result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

static sxml_status continue_function_call(sxml_xpath_lowering_machine *machine,
                                          sxml_xpath_lowering_frame *frame) {
    function_call_locals *locals = frame->locals;
    switch (frame->step) {
    case 0:
        /* A call written as such, not after an arrow. */
        locals->request = (function_call_request){
            .call_node = frame->node,
            .preparation_block = frame->block,
            .emission_block = frame->block,
            .has_leading_argument = false};
        frame->step = 1;
        return SXML_STATUS_OK;
    case 1:
        frame->step = 2;
        return begin_function_call(machine, frame);
    default: {
        sxml_status status = SXML_STATUS_OK;
        if (next_call_argument(machine, frame, &status)) {
            return status;
        }
        return finish_function_call(machine, frame);
    }
    }
}

/* A dynamic call (XPath 4.0, section 4.5.3) of function_item with the
   arguments of list (a POSITIONAL_ARGUMENT_LIST), after an arrow's
   value when has_leading_argument. With placeholders, fn:partial-apply
   with a map from positions to the supplied arguments (section 4.5.2.5). */
typedef struct dynamic_call_locals {
    dynamic_call_request request;
    size_t argument_count;
    size_t placeholder_count;
    /* The next argument and its index. */
    sxml_ast_node_index argument;
    size_t argument_index;
    /* argument_count atoms (owned memory 0) and, with placeholders, map
       entries (owned memory 1). */
    sxml_ir_atom *atoms;
    sxml_ir_map_entry *entries;
} dynamic_call_locals;

static sxml_status push_dynamic_call(sxml_xpath_lowering_machine *machine,
                                     const dynamic_call_request *request,
                                     sxml_ir_expression_index *expression) {
    sxml_xpath_lowering_frame *frame = NULL;
    sxml_status status = push_part_frame(
        machine,
        (part_frame_request){.procedure = SXML_LOWERING_PROCEDURE_DYNAMIC_CALL,
                             .node = request->node,
                             .block = request->block,
                             .destination = {.expression = expression},
                             .step = 0},
        &frame);
    if (status == SXML_STATUS_OK) {
        dynamic_call_locals *locals = frame->locals;
        locals->request = *request;
    }
    return status;
}

static sxml_status begin_dynamic_call_arguments(sxml_xpath_lowering_machine *machine,
                                                sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    dynamic_call_locals *locals = frame->locals;
    const dynamic_call_request *request = &locals->request;
    size_t argument_count = request->has_leading_argument ? 1U : 0U;
    size_t placeholder_count = 0;
    for (sxml_ast_node_index argument =
             child_of(state, request->list, SXML_AST_FIELD_ARGUMENT);
         argument.value != 0; argument = next_of(state, argument)) {
        argument_count += 1;
        if (node_of(state, argument)->kind ==
            SXML_AST_KIND_ARGUMENT_PLACEHOLDER) {
            placeholder_count += 1;
        }
    }
    sxml_status status = sxml_xpath_lowering_allocate_owned(
        machine, frame,
        (sxml_xpath_lowering_owned_request){.memory_index = 0,
                        .scratch = {.element_count = argument_count,
                                    .element_size = sizeof(sxml_ir_atom),
                                    .element_alignment = alignof(sxml_ir_atom)}});
    if (status == SXML_STATUS_OK && placeholder_count > 0) {
        status = sxml_xpath_lowering_allocate_owned(
            machine, frame,
            (sxml_xpath_lowering_owned_request){
                .memory_index = 1,
                .scratch = {.element_count = argument_count,
                            .element_size = sizeof(sxml_ir_map_entry),
                            .element_alignment = alignof(sxml_ir_map_entry)}});
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    locals->atoms = frame->owned_memory[0];
    locals->entries = frame->owned_memory[1];
    locals->argument_count = argument_count;
    locals->placeholder_count = placeholder_count;
    if (request->has_leading_argument) {
        locals->atoms[0] = request->leading_argument;
        locals->argument_index = 1;
    }
    locals->argument = child_of(state, request->list, SXML_AST_FIELD_ARGUMENT);
    return SXML_STATUS_OK;
}

/* The call itself, after the arguments. */
static sxml_status finish_dynamic_call(sxml_xpath_lowering_machine *machine,
                                       sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    dynamic_call_locals *locals = frame->locals;
    const dynamic_call_request *request = &locals->request;
    sxml_xpath_lowering_block *block = frame->block;
    sxml_ir_atom *atoms = locals->atoms;
    sxml_ir_expression_index result = {0};
    sxml_status status = SXML_STATUS_OK;
    if (locals->placeholder_count == 0) {
        sxml_ir_atom_list arguments = {0};
        status = sxml_ir_unit_add_atoms(
            state->unit,
            (sxml_ir_atom_view){.atoms = atoms,
                                .atom_count = locals->argument_count},
            &arguments);
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_add_expression(
                state,
                (sxml_xpath_lowering_expression_to_add){
                    .node = frame->node,
                    .expression = {
                        .expression_kind = SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL,
                        .dynamic_call = {.function_item = request->function_item,
                                         .arguments = arguments}}},
                &result);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowering_finish_frame(machine, frame, result);
    }
    /* Positions of the supplied arguments as xs:positiveInteger keys, the
       key type of fn:partial-apply's map (F&O 4.0). */
    size_t entry_count = 0;
    for (size_t position = 0;
         status == SXML_STATUS_OK && position < locals->argument_count;
         position += 1) {
        if (atoms[position].atom_kind == SXML_IR_ATOM_KIND_NONE) {
            continue;
        }
        sxml_ir_atom key = {0};
        status = add_atomic_constant(
            state,
            (atomic_constant){
                .type = sxml_builtin_type_identifier(SXML_TYPE_XS_POSITIVE_INTEGER),
                .datum = {.datum_kind = SXML_DATUM_KIND_INTEGER,
                          .datum_details = {.integer = (int64_t)position + 1}}},
            &key);
        locals->entries[entry_count] =
            (sxml_ir_map_entry){.key = key, .value = atoms[position]};
        entry_count += 1;
    }
    sxml_ir_map_entry_list entry_list = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_map_entries(
            state->unit,
            (sxml_ir_map_entry_view){.map_entries = locals->entries,
                                     .map_entry_count = entry_count},
            &entry_list);
    }
    sxml_ir_expression_index map = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = frame->node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_MAP_CONSTRUCTOR,
                    .map_constructor = {.entries = entry_list}}},
            &map);
    }
    /* One partially applied function for each function item of the
       target (XPath 4.0, section 4.6.4): a MAP over the target whose body
       applies fn:partial-apply to the focus. */
    sxml_ir_slot function_slot = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_slot(state, &function_slot);
    }
    call_argument call_arguments[2] = {
        {.is_placeholder = false, .atom = sxml_ir_slot_atom(function_slot)},
        {.is_placeholder = false, .atom = {0}}};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = block,
                                                      .expression = map},
            &call_arguments[1].atom);
    }
    sxml_function_entry entry = {0};
    if (status == SXML_STATUS_OK) {
        status = find_builtin_function(
            state,
            (builtin_function_request){
                .node = frame->node,
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("partial-apply"),
                .arity = 2},
            &entry);
    }
    if (status == SXML_STATUS_OK) {
        const prepared_call call = {.node = frame->node,
                                    .entry = entry,
                                    .arguments = call_arguments,
                                    .argument_count = 2,
                                    .placeholder_count = 0};
        status = emit_call(state,
                           (call_emission){.block = block,
                                           .call = &call,
                                           .coerces_arguments = false},
                           &result);
    }
    /* The arguments must be as many as the function item's arity, as for
       a dynamic call without placeholders (XPath 4.0, 4.6.4: supplied
       arguments are converted "using the rules for dynamic function
       calls"; 4.6.2: XPTY0004 otherwise), which fn:partial-apply, taking
       any positions, does not check. */
    sxml_xpath_lowering_block body_block = {{0}, {0}};
    const sxml_ir_atom function_atom = sxml_ir_slot_atom(function_slot);
    sxml_ir_atom arity = {0};
    if (status == SXML_STATUS_OK) {
        status = bind_builtin_call(
            state,
            &(builtin_call_request){
                .function = {.node = frame->node,
                             .local_name = SXML_BYTE_VIEW_FROM_LITERAL("function-arity"),
                             .arity = 1},
                .block = &body_block,
                .arguments = {.atoms = &function_atom, .atom_count = 1}},
            &arity);
    }
    sxml_ir_atom argument_count = {0};
    if (status == SXML_STATUS_OK) {
        status = add_integer_atom(state, (int64_t)locals->argument_count, &argument_count);
    }
    sxml_ir_atom has_arity = {0};
    if (status == SXML_STATUS_OK) {
        status = bind_new_expression(
            state,
            (expression_in_block){
                .block = &body_block,
                .node = frame->node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_BINARY,
                               .binary = {.operator = SXML_IR_BINARY_OPERATOR_VALUE_EQUAL,
                                          .left_operand = arity,
                                          .right_operand = argument_count}}},
            &has_arity);
    }
    sxml_ir_expression_index wrong_arity = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_raise(
            state,
            (sxml_xpath_lowering_raise_request){
                .node = frame->node,
                .error_status = SXML_STATUS_TYPE_ERROR,
                .code_local_name = SXML_BYTE_VIEW_FROM_LITERAL("XPTY0004"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "a dynamic partial application has another number of arguments than "
                    "the function item's arity (XPath 4.0, 4.6.4)")},
            &wrong_arity);
    }
    if (status == SXML_STATUS_OK) {
        status = add_conditional(state,
                                 (conditional_request){.node = frame->node,
                                                       .condition = has_arity,
                                                       .then_branch = result,
                                                       .else_branch = wrong_arity},
                                 &result);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state, (sxml_xpath_lowering_block_result){.block = body_block, .result = result},
            &result);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_ir_expression_index body = result;
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = frame->node,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_MAP,
                               .map = {.input = request->function_item,
                                       .focus = {.context_value = function_slot},
                                       .body = body,
                                       .flags = 0}}},
            &result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

static sxml_status continue_dynamic_call(sxml_xpath_lowering_machine *machine,
                                         sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    dynamic_call_locals *locals = frame->locals;
    switch (frame->step) {
    case 0:
        frame->step = 1;
        if (locals->request.function_node.value == 0) {
            return SXML_STATUS_OK;
        }
        return sxml_xpath_lowering_call_atom(
            machine, (sxml_xpath_lowering_atom_call){
                         .node = locals->request.function_node,
                         .block = locals->request.function_block,
                         .atom = &locals->request.function_item});
    case 1:
        frame->step = 2;
        return begin_dynamic_call_arguments(machine, frame);
    default:
        while (locals->argument.value != 0) {
            const sxml_ast_node_index argument = locals->argument;
            locals->argument = next_of(state, argument);
            const size_t argument_index = locals->argument_index;
            locals->argument_index += 1;
            if (node_of(state, argument)->kind ==
                SXML_AST_KIND_ARGUMENT_PLACEHOLDER) {
                locals->atoms[argument_index] =
                    (sxml_ir_atom){.atom_kind = SXML_IR_ATOM_KIND_NONE};
                continue;
            }
            return sxml_xpath_lowering_call_atom(machine,
                             (sxml_xpath_lowering_atom_call){.node = argument,
                                         .block = frame->block,
                                         .atom = &locals->atoms[argument_index]});
        }
        return finish_dynamic_call(machine, frame);
    }
}

/* ----------------------------------------------------- Inline functions */

typedef struct inline_function_locals {
    bool has_signature;
    size_t parameter_count;
    sxml_sequence_type result_type;
    sxml_ir_function_index function;
    sxml_xpath_lowering_function_frame function_frame;
    /* The body's block, in the new function. */
    sxml_xpath_lowering_block block;
    sxml_ast_node_index body_node;
    sxml_ir_expression_index result;
} inline_function_locals;

/* The signature and free variables of an inline function, then its body
   in a new IR function. */
static sxml_status begin_inline_function(sxml_xpath_lowering_machine *machine,
                                         sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    inline_function_locals *locals = frame->locals;
    const sxml_ast_node_index node = frame->node;
    const bool has_signature =
        (node_of(state, node)->flags & SXML_AST_FLAG_HAS_SIGNATURE) != 0;
    size_t parameter_count = 0;
    for (sxml_ast_node_index parameter =
             child_of(state, node, SXML_AST_FIELD_PARAMETER);
         parameter.value != 0; parameter = next_of(state, parameter)) {
        parameter_count += 1;
    }
    if (!has_signature) {
        /* A focus function (XPath 4.0, section 4.5.6.2): one parameter of
           type item()*, which becomes the context value. */
        parameter_count = 1;
    }
    if (parameter_count >= UINT32_MAX / 2) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    sxml_status status = sxml_xpath_lowering_allocate_owned(
        machine, frame,
        (sxml_xpath_lowering_owned_request){.memory_index = 0,
                        .scratch = {.element_count = parameter_count,
                                    .element_size = sizeof(sxml_sequence_type),
                                    .element_alignment =
                                        alignof(sxml_sequence_type)}});
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowering_allocate_owned(
            machine, frame,
            (sxml_xpath_lowering_owned_request){.memory_index = 1,
                            .scratch = {.element_count = parameter_count,
                                        .element_size = sizeof(sxml_name_identifier),
                                        .element_alignment =
                                            alignof(sxml_name_identifier)}});
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_sequence_type *parameter_types = frame->owned_memory[0];
    sxml_name_identifier *parameter_names = frame->owned_memory[1];
    if (!has_signature) {
        parameter_types[0] = (sxml_sequence_type){
            .item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
            .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE};
        parameter_names[0] = (sxml_name_identifier){.index = 0};
    }
    size_t parameter_index = 0;
    for (sxml_ast_node_index parameter =
             has_signature ? child_of(state, node, SXML_AST_FIELD_PARAMETER)
                           : (sxml_ast_node_index){.value = 0};
         status == SXML_STATUS_OK && parameter.value != 0;
         parameter = next_of(state, parameter)) {
        status = sxml_xpath_lowerer_resolve_variable_name(
            state, child_of(state, parameter, SXML_AST_FIELD_NAME),
            &parameter_names[parameter_index]);
        for (size_t earlier_index = 0;
             status == SXML_STATUS_OK && earlier_index < parameter_index;
             earlier_index += 1) {
            if (parameter_names[earlier_index].index ==
                parameter_names[parameter_index].index) {
                /* XPath 4.0, section 4.5.6: parameter names are distinct. */
                status = sxml_xpath_lowerer_report_static_error(
                    state, parameter,
                    SXML_BYTE_VIEW_FROM_LITERAL("XQST0039 two parameters of a "
                                                "function have the same name"));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = resolve_declared_type(
                state, child_of(state, parameter, SXML_AST_FIELD_TYPE),
                &parameter_types[parameter_index]);
        }
        parameter_index += 1;
    }
    if (status == SXML_STATUS_OK) {
        status = resolve_declared_type(
            state, child_of(state, node, SXML_AST_FIELD_RETURN_TYPE),
            &locals->result_type);
    }
    sxml_type_identifier signature = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_register_signature(
            state,
            (sxml_xpath_lowering_signature_request){
                .parameter_types = {.sequence_types = parameter_types,
                                    .sequence_type_count = parameter_count},
                .result_type = locals->result_type},
            &signature);
    }
    free_variables variables = {0};
    if (status == SXML_STATUS_OK) {
        status = find_free_variables(
            state,
            (free_variable_request){
                .function_node = node,
                .first_slot = (uint32_t)parameter_count + 1U},
            &variables);
    }
    /* The frame owns them from here on. */
    frame->owned_memory[2] = variables.outer_atoms;
    frame->owned_memory[3] = variables.captures;
    if (status == SXML_STATUS_OK) {
        status = add_closure_function(
            state,
            (closure_request){
                .node = node,
                .signature = signature,
                .parameter_count = (uint32_t)parameter_count,
                .captured_atoms = {.atoms = variables.outer_atoms,
                                   .atom_count = variables.captured_count}},
            &locals->function);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    locals->has_signature = has_signature;
    locals->parameter_count = parameter_count;
    locals->function_frame = (sxml_xpath_lowering_function_frame){
        .function = {.function_index = locals->function,
                     .function_level = state->function->function_level + 1U,
                     .slot_count =
                         (uint32_t)(parameter_count + variables.captured_count),
                     .captures = variables.captures,
                     .capture_count = variables.capture_count},
        .focus = {.kind = has_signature ? SXML_XPATH_LOWERING_FOCUS_KIND_ABSENT
                                        : SXML_XPATH_LOWERING_FOCUS_KIND_FIXED,
                  .fixed_value = sxml_ir_slot_atom((sxml_ir_slot){.value = 1})},
    };
    sxml_xpath_lowerer_enter_function(state, &locals->function_frame);
    /* XSLT 4.0, 26.3.1: a dynamic function call has no current output URI. */
    if (state->language == SXML_LANGUAGE_XSLT) {
        status = push_cleared_output_uri(state);
    }
    for (size_t name_index = 0;
         status == SXML_STATUS_OK && has_signature && name_index < parameter_count;
         name_index += 1) {
        status = sxml_xpath_lowerer_push_variable(
            state,
            (sxml_xpath_lowering_scope_entry){
                .variable_name = parameter_names[name_index],
                .function_level = locals->function_frame.function.function_level,
                .atom = sxml_ir_slot_atom((sxml_ir_slot){.value = (uint32_t)name_index + 1U})});
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    locals->body_node = child_of(state, node, SXML_AST_FIELD_BODY);
    return sxml_xpath_lowering_call_expression(
        machine, (sxml_xpath_lowering_expression_call){.node = locals->body_node,
                                   .block = &locals->block,
                                   .is_body = false,
                                   .destination = {.expression = &locals->result}});
}

static sxml_status finish_inline_function(sxml_xpath_lowering_machine *machine,
                                          sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    inline_function_locals *locals = frame->locals;
    sxml_ir_expression_index result = locals->result;
    sxml_status status = SXML_STATUS_OK;
    if (!accepts_everything(locals->result_type)) {
        /* The declared result type is checked by coercion (XPath 4.0,
           section 4.5.6). */
        sxml_ir_atom value = {0};
        status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = &locals->block,
                                                      .expression = result},
            &value);
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_add_expression(
                state,
                (sxml_xpath_lowering_expression_to_add){
                    .node = locals->body_node,
                    .expression = {
                        .expression_kind = SXML_IR_EXPRESSION_KIND_COERCE,
                        .coercion = {.value = value,
                                     .sequence_type = locals->result_type,
                                     .role = SXML_IR_COERCION_ROLE_FUNCTION_RESULT}}},
                &result);
        }
    }
    sxml_ir_expression_index body = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state,
            (sxml_xpath_lowering_block_result){.block = locals->block,
                                               .result = result},
            &body);
    }
    sxml_xpath_lowerer_leave_function(state, &locals->function_frame);
    if (status == SXML_STATUS_OK) {
        sxml_ir_function_replacement replacement = {
            .index = locals->function,
            .function = *sxml_ir_unit_get_function(state->unit, locals->function)};
        replacement.function.body = body;
        replacement.function.slot_count =
            locals->function_frame.function.slot_count;
        /* XQuery 4.0, 4.5.6: an inline function's %annotations. */
        status = sxml_xpath_lowerer_read_annotations(state, frame->node,
                                                     &replacement.function.function_annotations);
        if (status == SXML_STATUS_OK) {
            status = sxml_ir_unit_replace_function(state->unit, &replacement);
        }
    }
    sxml_ir_expression_index definition = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = frame->node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_FUNCTION_DEFINITION,
                    .function_definition = {.function = locals->function}}},
            &definition);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, definition);
}

static sxml_status continue_inline_function(sxml_xpath_lowering_machine *machine,
                                            sxml_xpath_lowering_frame *frame) {
    if (frame->step == 0) {
        frame->step = 1;
        return begin_inline_function(machine, frame);
    }
    return finish_inline_function(machine, frame);
}

/* ------------------------------------------------------- FLWOR, some */

/* One binding of a FLWOR or quantified expression, from cursor on, then
   result; each binding is a frame whose body is the next one's. */
typedef struct binding_locals {
    binding_cursor cursor;
    /* FLWOR: the return value; quantified: the condition. */
    sxml_ast_node_index result;
    /* QUANTIFIED's quantifier, for a quantified expression. */
    bool is_quantified;
    sxml_ir_quantifier quantifier;
    sxml_ir_atom value;
    sxml_ir_slot item;
    sxml_ir_slot position;
    /* A for binding's score (Full Text 3.0, 2.3.1), bound in the body. */
    sxml_ir_atom score;
    size_t scope_mark;
    /* A for or quantifier binding's body. */
    sxml_xpath_lowering_block body_block;
    sxml_ir_expression_index rest;
} binding_locals;

/* Steps of a binding frame. */
enum {
    SXML_LOWERING_BINDING_STEP_FROM_EXPRESSION = 0,
    SXML_LOWERING_BINDING_STEP_BINDING = 1,
    SXML_LOWERING_BINDING_STEP_ITERATING_VALUE = 2,
    SXML_LOWERING_BINDING_STEP_LET_VALUE = 3,
    SXML_LOWERING_BINDING_STEP_ITERATING_REST = 4,
    SXML_LOWERING_BINDING_STEP_LET_REST = 5,
    SXML_LOWERING_BINDING_STEP_RESULT = 6,
    SXML_LOWERING_BINDING_STEP_ITERATING_SCORE = 7,
};

/* Pushes the frame of the binding after the current one, lowered in
   block. */
static sxml_status push_next_binding(sxml_xpath_lowering_machine *machine,
                                     sxml_xpath_lowering_frame *frame,
                                     sxml_xpath_lowering_block *block) {
    binding_locals *locals = frame->locals;
    sxml_xpath_lowering_frame *next = NULL;
    sxml_status status = push_part_frame(
        machine,
        (part_frame_request){.procedure = SXML_LOWERING_PROCEDURE_BINDING,
                             .node = frame->node,
                             .block = block,
                             .destination = {.expression = &locals->rest},
                             .step = SXML_LOWERING_BINDING_STEP_BINDING},
        &next);
    if (status == SXML_STATUS_OK) {
        binding_locals *next_locals = next->locals;
        next_locals->cursor = next_binding(machine->state, locals->cursor);
        next_locals->result = locals->result;
        next_locals->is_quantified = locals->is_quantified;
        next_locals->quantifier = locals->quantifier;
    }
    return status;
}

/* The binding at the cursor; the result after the last. */
static sxml_status begin_binding(sxml_xpath_lowering_machine *machine,
                                 sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    binding_locals *locals = frame->locals;
    const sxml_ast_node_index binding = locals->cursor.binding;
    if (binding.value == 0) {
        /* The return value, or the condition whose effective boolean value
           QUANTIFIED takes (XPath 4.0, section 4.15). */
        frame->step = SXML_LOWERING_BINDING_STEP_RESULT;
        return sxml_xpath_lowering_call_expression(
            machine, (sxml_xpath_lowering_expression_call){.node = locals->result,
                                       .block = frame->block,
                                       .is_body = false,
                                       .destination = {.expression = &locals->rest}});
    }
    switch ((uint32_t)node_of(state, binding)->kind) {
    case SXML_AST_KIND_FOR_ITEM_BINDING:
    case SXML_AST_KIND_FOR_MEMBER_BINDING:
    case SXML_AST_KIND_FOR_ENTRY_BINDING:
    case SXML_AST_KIND_QUANTIFIER_BINDING:
        frame->step = SXML_LOWERING_BINDING_STEP_ITERATING_VALUE;
        return sxml_xpath_lowering_call_atom(
            machine,
            (sxml_xpath_lowering_atom_call){
                .node = child_of(state, binding, SXML_AST_FIELD_SEQUENCE),
                .block = frame->block,
                .atom = &locals->value});
    case SXML_AST_KIND_LET_VALUE_BINDING:
    case SXML_AST_KIND_LET_SEQUENCE_BINDING:
    case SXML_AST_KIND_LET_ARRAY_BINDING:
    case SXML_AST_KIND_LET_MAP_BINDING:
        /* "let" (XPath 4.0, section 4.13.2): the value bound once. */
        frame->step = SXML_LOWERING_BINDING_STEP_LET_VALUE;
        return sxml_xpath_lowering_call_atom(
            machine, (sxml_xpath_lowering_atom_call){
                         .node = child_of(state, binding, SXML_AST_FIELD_VALUE),
                         .block = frame->block,
                         .atom = &locals->value});
    default:
        return sxml_xpath_lowerer_report_unsupported(
            state, binding,
            SXML_BYTE_VIEW_FROM_LITERAL("this binding is not lowered"));
    }
}

/*
 * The binding collection of "for member" and "for key/value" (XPath 4.0,
 * section 4.13.1) as a sequence to iterate: the members of each array as
 * single-member arrays (array:split, whose argument coercion accepts a
 * JNode wrapping an array and raises a type error for anything else), or
 * the entries of each map as single-entry maps (map:entries), in order,
 * so that the position variable counts across all of them. Replaces
 * locals->value.
 */
static sxml_status expand_binding_collection(sxml_xpath_lowerer *state,
                                             sxml_xpath_lowering_frame *frame) {
    binding_locals *locals = frame->locals;
    const sxml_ast_node_index binding = locals->cursor.binding;
    const bool is_member =
        node_of(state, binding)->kind == SXML_AST_KIND_FOR_MEMBER_BINDING;
    sxml_ir_slot container = {0};
    sxml_status status = sxml_xpath_lowerer_add_slot(state, &container);
    sxml_xpath_lowering_block body_block = {{0}, {0}};
    sxml_ir_atom parts = {0};
    if (status == SXML_STATUS_OK) {
        const sxml_ir_atom container_atom = sxml_ir_slot_atom(container);
        status = bind_builtin_call(
            state,
            &(builtin_call_request){
                .function = {.node = binding,
                             .function_namespace =
                                 is_member ? SXML_NAMESPACE_ARRAY_FUNCTIONS
                                           : SXML_NAMESPACE_MAP_FUNCTIONS,
                             .local_name =
                                 is_member ? SXML_BYTE_VIEW_FROM_LITERAL("split")
                                           : SXML_BYTE_VIEW_FROM_LITERAL("entries"),
                             .arity = 1},
                .block = &body_block,
                .arguments = {.atoms = &container_atom, .atom_count = 1}},
            &parts);
    }
    sxml_ir_expression_index parts_expression = {0};
    if (status == SXML_STATUS_OK) {
        status = add_atom_expression(
            state, (atom_at){.node = binding, .atom = parts}, &parts_expression);
    }
    sxml_ir_expression_index body = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_finish_block(
            state,
            (sxml_xpath_lowering_block_result){.block = body_block,
                                               .result = parts_expression},
            &body);
    }
    sxml_ir_expression_index map = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = binding,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_MAP,
                               .map = {.input = locals->value,
                                       .focus = {.context_value = container},
                                       .body = body,
                                       .flags = 0}}},
            &map);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_bind_expression(
        state,
        (sxml_xpath_lowering_expression_in_block){.block = frame->block,
                                                  .expression = map},
        &locals->value);
}

/* One variable of a "for key/value" binding: the variable node and the
   function of the item (an entry's map) that gives its value. */
typedef struct part_variable {
    sxml_ast_node_index variable;
    sxml_well_known_namespace function_namespace;
    sxml_byte_view local_name;
} part_variable;

static sxml_status push_part_variable(sxml_xpath_lowerer *state,
                                      sxml_xpath_lowering_frame *frame,
                                      part_variable request) {
    binding_locals *locals = frame->locals;
    const sxml_ir_atom item = sxml_ir_slot_atom(locals->item);
    sxml_ir_atom value = {0};
    sxml_status status = bind_builtin_call(
        state,
        &(builtin_call_request){
            .function = {.node = request.variable,
                         .function_namespace = request.function_namespace,
                         .local_name = request.local_name,
                         .arity = 1},
            .block = &locals->body_block,
            .arguments = {.atoms = &item, .atom_count = 1}},
        &value);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_push_typed_variable(
        state, (sxml_xpath_lowering_typed_variable){.block = &locals->body_block,
                                                    .variable = request.variable,
                                                    .value = value});
}

/* The member of the single-member array in the item slot, bound in the
   body: item?1. */
static sxml_status bind_split_member(sxml_xpath_lowerer *state,
                                     sxml_xpath_lowering_frame *frame,
                                     sxml_ir_atom *member) {
    binding_locals *locals = frame->locals;
    sxml_ir_atom one = {0};
    sxml_status status =
        get_shared_constant(state, SXML_LOWERING_SHARED_CONSTANT_ONE, &one);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return bind_new_expression(
        state,
        (expression_in_block){
            .block = &locals->body_block,
            .node = locals->cursor.binding,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_LOOKUP,
                           .lookup = {.value = sxml_ir_slot_atom(locals->item), .key = one}}},
        member);
}

/* The range variables of a for or quantifier binding, bound in the body
   to the item slot: the item itself, a member (the single-member array's
   member), or an entry's key (map:keys) and value (map:items) (XPath 4.0,
   section 4.13.1). */
static sxml_status push_range_variables(sxml_xpath_lowerer *state,
                                        sxml_xpath_lowering_frame *frame) {
    binding_locals *locals = frame->locals;
    const sxml_ast_node_index binding = locals->cursor.binding;
    switch ((uint32_t)node_of(state, binding)->kind) {
    case SXML_AST_KIND_FOR_MEMBER_BINDING: {
        sxml_ir_atom member = {0};
        const sxml_status status = bind_split_member(state, frame, &member);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowerer_push_typed_variable(
            state,
            (sxml_xpath_lowering_typed_variable){
                .block = &locals->body_block,
                .variable = child_of(state, binding, SXML_AST_FIELD_VARIABLE),
                .value = member});
    }
    case SXML_AST_KIND_FOR_ENTRY_BINDING: {
        const sxml_ast_node_index key = child_of(
            state, child_of(state, binding, SXML_AST_FIELD_KEY),
            SXML_AST_FIELD_VARIABLE);
        const sxml_ast_node_index value = child_of(
            state, child_of(state, binding, SXML_AST_FIELD_VALUE),
            SXML_AST_FIELD_VARIABLE);
        sxml_status status = SXML_STATUS_OK;
        if (key.value != 0 && value.value != 0) {
            declared_name same = {.is_declared = false};
            sxml_name_identifier key_name = {0};
            status = sxml_xpath_lowerer_resolve_variable_name(
                state, child_of(state, key, SXML_AST_FIELD_NAME), &key_name);
            if (status == SXML_STATUS_OK) {
                status = variable_declares(
                    state, (declared_name_query){.binding = value, .name = key_name},
                    &same);
            }
            if (status == SXML_STATUS_OK && same.is_declared) {
                /* XPath 4.0, section 4.13.1: the key and value variables
                   have distinct names. */
                return sxml_xpath_lowerer_report_static_error(
                    state, value,
                    SXML_BYTE_VIEW_FROM_LITERAL(
                        "XQST0089 the key and value variables have the same "
                        "name"));
            }
        }
        if (status == SXML_STATUS_OK && key.value != 0) {
            status = push_part_variable(
                state, frame,
                (part_variable){.variable = key,
                                .function_namespace = SXML_NAMESPACE_MAP_FUNCTIONS,
                                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("keys")});
        }
        if (status == SXML_STATUS_OK && value.value != 0) {
            status = push_part_variable(
                state, frame,
                (part_variable){.variable = value,
                                .function_namespace = SXML_NAMESPACE_MAP_FUNCTIONS,
                                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("items")});
        }
        return status;
    }
    default:
        return sxml_xpath_lowerer_push_typed_variable(
            state,
            (sxml_xpath_lowering_typed_variable){
                .block = &locals->body_block,
                .variable = child_of(state, binding, SXML_AST_FIELD_VARIABLE),
                .value = sxml_ir_slot_atom(locals->item)});
    }
}

/* The score of a for binding with a score variable (Full Text 3.0,
   2.3.1): the feature's for score procedure, before the binding's
   variables are in scope, as XQuery's for clause lowers it (D235). Only
   grammars/xpath_full_text, which the feature brings, has the syntax. */
static sxml_status call_for_score(sxml_xpath_lowering_machine *machine,
                                  sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    binding_locals *locals = frame->locals;
    const sxml_full_text_operations *operations = sxml_processor_find_optional_feature(
        state->static_context->processor, SXML_OPTIONAL_FEATURE_KIND_FULL_TEXT);
    if (operations == NULL) {
        return sxml_xpath_lowerer_report_unsupported(
            state, locals->cursor.binding,
            SXML_BYTE_VIEW_FROM_LITERAL("score variables need the optional feature full-text"));
    }
    frame->step = SXML_LOWERING_BINDING_STEP_ITERATING_SCORE;
    return operations->call_for_score(
        machine, &(sxml_xquery_full_text_for_score_request){
                     .binding = locals->cursor.binding,
                     .item = sxml_ir_slot_atom(locals->item),
                     .block = &locals->body_block,
                     .score = &locals->score});
}

/* A for or quantifier binding, its sequence lowered: a MAP or QUANTIFIED
   over it whose body is the rest of the bindings. */
static sxml_status continue_iterating_binding(sxml_xpath_lowering_machine *machine,
                                              sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    binding_locals *locals = frame->locals;
    const sxml_ast_node_index binding = locals->cursor.binding;
    const sxml_ast_node_index positional =
        child_of(state, binding, SXML_AST_FIELD_POSITION);
    const sxml_ast_node_index score = child_of(state, binding, SXML_AST_FIELD_SCORE);
    bool binds_variables = false;
    if (frame->step == SXML_LOWERING_BINDING_STEP_ITERATING_VALUE) {
        frame->step = SXML_LOWERING_BINDING_STEP_ITERATING_REST;
        const sxml_ast_kind kind = node_of(state, binding)->kind;
        sxml_status status = SXML_STATUS_OK;
        if (kind == SXML_AST_KIND_FOR_MEMBER_BINDING ||
            kind == SXML_AST_KIND_FOR_ENTRY_BINDING) {
            status = expand_binding_collection(state, frame);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_add_slot(state, &locals->item);
        }
        if (status == SXML_STATUS_OK && positional.value != 0) {
            status = sxml_xpath_lowerer_add_slot(state, &locals->position);
        }
        locals->scope_mark = state->scope_entry_count;
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (score.value != 0) {
            return call_for_score(machine, frame);
        }
        binds_variables = true;
    } else if (frame->step == SXML_LOWERING_BINDING_STEP_ITERATING_SCORE) {
        frame->step = SXML_LOWERING_BINDING_STEP_ITERATING_REST;
        binds_variables = true;
    }
    if (binds_variables) {
        sxml_status status = push_range_variables(state, frame);
        if (status == SXML_STATUS_OK && positional.value != 0) {
            sxml_name_identifier position_name = {0};
            status = sxml_xpath_lowerer_resolve_variable_name(
                state, child_of(state, positional, SXML_AST_FIELD_NAME),
                &position_name);
            declared_name same = {.is_declared = false};
            if (status == SXML_STATUS_OK) {
                /* The binding's variables other than the position one. */
                const sxml_ast_node_index range_variables[3] = {
                    child_of(state, binding, SXML_AST_FIELD_VARIABLE),
                    child_of(state, child_of(state, binding, SXML_AST_FIELD_KEY),
                             SXML_AST_FIELD_VARIABLE),
                    child_of(state, child_of(state, binding, SXML_AST_FIELD_VALUE),
                             SXML_AST_FIELD_VARIABLE)};
                for (size_t variable_index = 0;
                     status == SXML_STATUS_OK && !same.is_declared &&
                     variable_index < 3;
                     variable_index += 1) {
                    if (range_variables[variable_index].value != 0) {
                        status = variable_declares(
                            state,
                            (declared_name_query){
                                .binding = range_variables[variable_index],
                                .name = position_name},
                            &same);
                    }
                }
            }
            if (status == SXML_STATUS_OK && same.is_declared) {
                /* XPath 4.0, section 4.13.1: the position variable's name
                   differs from the range variables'. */
                status = sxml_xpath_lowerer_report_static_error(
                    state, positional,
                    SXML_BYTE_VIEW_FROM_LITERAL(
                        "XQST0089 the position variable has the name of a "
                        "range variable"));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_xpath_lowerer_push_variable(
                    state,
                    (sxml_xpath_lowering_scope_entry){.variable_name = position_name,
                                  .function_level = state->function->function_level,
                                  .atom = sxml_ir_slot_atom(locals->position)});
            }
        }
        if (status == SXML_STATUS_OK && score.value != 0) {
            /* "score $s" (Full Text 3.0, 2.3.1; its name differs from the
               binding's others, XQST0089, by the feature's static rules). */
            sxml_name_identifier score_name = {0};
            status = sxml_xpath_lowerer_resolve_variable_name(
                state, child_of(state, score, SXML_AST_FIELD_NAME), &score_name);
            if (status == SXML_STATUS_OK) {
                status = sxml_xpath_lowerer_push_variable(
                    state, (sxml_xpath_lowering_scope_entry){
                               .variable_name = score_name,
                               .function_level = state->function->function_level,
                               .atom = locals->score});
            }
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return push_next_binding(machine, frame, &locals->body_block);
    }
    sxml_ir_expression_index body = {0};
    sxml_status status = sxml_xpath_lowerer_finish_block(
        state,
        (sxml_xpath_lowering_block_result){.block = locals->body_block,
                                           .result = locals->rest},
        &body);
    state->scope_entry_count = locals->scope_mark;
    sxml_ir_expression_index result = {0};
    if (status == SXML_STATUS_OK && locals->is_quantified) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = binding,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_QUANTIFIED,
                    .quantified = {.quantifier = locals->quantifier,
                                   .input = locals->value,
                                   .variable = locals->item,
                                   .condition = body}}},
            &result);
    } else if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = binding,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_MAP,
                               .map = {.input = locals->value,
                                       .focus = {.context_value = locals->item,
                                                 .context_position =
                                                     locals->position},
                                       .body = body,
                                       .flags = 0}}},
            &result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* The value of variable number variable_number (from 1) of a
   destructuring let over the coerced value (XPath 4.0, section 4.13.2):
   fn:items-at(V, i), and fn:subsequence(V, n) for the last of n, of a
   sequence; V?i of an array; V?name, name the variable's local name, of a
   map. */
typedef struct destructured_part {
    /* The binding's frame: its block and the coerced value. */
    sxml_xpath_lowering_frame *frame;
    sxml_ast_node_index variable;
    uint32_t variable_number;
    bool is_last;
    /* A map binding's declared record type with named fields; 0 for none. */
    sxml_type_identifier record_type;
} destructured_part;

static sxml_status bind_destructured_part(sxml_xpath_lowerer *state,
                                          destructured_part request,
                                          sxml_ir_atom *atom) {
    sxml_xpath_lowering_frame *frame = request.frame;
    const binding_locals *locals = frame->locals;
    const sxml_ast_kind kind = node_of(state, locals->cursor.binding)->kind;
    sxml_ir_atom key = {0};
    sxml_status status = SXML_STATUS_OK;
    if (kind == SXML_AST_KIND_LET_MAP_BINDING) {
        const sxml_ast_node *name = node_of(
            state, child_of(state, request.variable, SXML_AST_FIELD_NAME));
        const sxml_byte_view local_name =
            sxml_ast_get_text(state->ast, name->payload.name.local_name);
        size_t field_index = 0;
        if (request.record_type.index != 0 &&
            !sxml_type_registry_find_record_field(
                state->type_registry,
                (sxml_record_field_query){.record_type = request.record_type,
                                          .field_name = local_name},
                &field_index)) {
            /* XPath 4.0, section 4.13.2: a record type without the field
               is a type error. */
            sxml_ir_expression_index raise = {0};
            status = sxml_xpath_lowerer_add_raise(
                state,
                (sxml_xpath_lowering_raise_request){
                    .node = request.variable,
                    .error_status = SXML_STATUS_TYPE_ERROR,
                    .code_local_name = SXML_BYTE_VIEW_FROM_LITERAL("XPTY0004"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "the record type has no field of the variable's name")},
                &raise);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            return bind_in_block(
                state, (binding_request){.block = frame->block, .expression = raise},
                atom);
        }
        status = sxml_xpath_lowerer_add_string_constant(state, local_name, &key);
    } else {
        status = sxml_xpath_lowerer_add_item_constant(
            state, sxml_atomic_item_from_integer(request.variable_number), &key);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (kind != SXML_AST_KIND_LET_SEQUENCE_BINDING) {
        sxml_ir_expression_index lookup = {0};
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = request.variable,
                .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_LOOKUP,
                               .lookup = {.value = locals->value, .key = key}}},
            &lookup);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return bind_in_block(
            state, (binding_request){.block = frame->block, .expression = lookup},
            atom);
    }
    const sxml_ir_atom arguments[2] = {locals->value, key};
    return bind_builtin_call(
        state,
        &(builtin_call_request){
            .function = {.node = request.variable,
                         .function_namespace = SXML_NAMESPACE_FUNCTIONS,
                         .local_name = request.is_last
                                           ? SXML_BYTE_VIEW_FROM_LITERAL("subsequence")
                                           : SXML_BYTE_VIEW_FROM_LITERAL("items-at"),
                         .arity = 2},
            .block = frame->block,
            .arguments = {.atoms = arguments, .atom_count = 2}},
        atom);
}

/* "let $(...)", "let $[...]" and "let ${...}" (XPath 4.0, section
   4.13.2): the value coerced to the declared type (item()*, or a single
   array(*) or map(*) without one), then each variable bound to its part
   in order, so that a later variable of the same name occludes an
   earlier one. */
static sxml_status push_destructured_variables(sxml_xpath_lowerer *state,
                                               sxml_xpath_lowering_frame *frame) {
    binding_locals *locals = frame->locals;
    const sxml_ast_node_index binding = locals->cursor.binding;
    const sxml_ast_kind kind = node_of(state, binding)->kind;
    const sxml_ast_node_index declaration =
        child_of(state, binding, SXML_AST_FIELD_TYPE);
    sxml_sequence_type declared_type = {
        .item_type = sxml_builtin_type_identifier(
            kind == SXML_AST_KIND_LET_ARRAY_BINDING ? SXML_TYPE_ARRAY
            : kind == SXML_AST_KIND_LET_MAP_BINDING ? SXML_TYPE_MAP
                                                    : SXML_TYPE_ITEM),
        .occurrence = kind == SXML_AST_KIND_LET_SEQUENCE_BINDING
                          ? SXML_OCCURRENCE_ZERO_OR_MORE
                          : SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_sequence_type single_type = declared_type;
    sxml_status status = SXML_STATUS_OK;
    if (declaration.value != 0) {
        status = resolve_declared_type(state, declaration, &declared_type);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_coerce_atom(
            state,
            (sxml_xpath_lowering_coercion_request){
                .block = frame->block,
                .node = binding,
                .value = locals->value,
                .sequence_type = declared_type,
                .role = SXML_IR_COERCION_ROLE_VARIABLE},
            &locals->value);
    }
    if (status == SXML_STATUS_OK && declaration.value != 0 &&
        kind != SXML_AST_KIND_LET_SEQUENCE_BINDING) {
        /* The coerced value must be a single array or map whatever the
           declared type allows (XPTY0004). */
        status = sxml_xpath_lowerer_coerce_atom(
            state,
            (sxml_xpath_lowering_coercion_request){
                .block = frame->block,
                .node = binding,
                .value = locals->value,
                .sequence_type = single_type,
                .role = SXML_IR_COERCION_ROLE_VARIABLE},
            &locals->value);
    }
    sxml_type_identifier record_type = {.index = 0};
    sxml_type_description description = {0};
    if (status == SXML_STATUS_OK && declaration.value != 0 &&
        kind == SXML_AST_KIND_LET_MAP_BINDING &&
        sxml_type_registry_describe_type(state->type_registry,
                                         declared_type.item_type,
                                         &description) == SXML_STATUS_OK &&
        description.variety == SXML_TYPE_VARIETY_RECORD &&
        !description.variety_details.record_type.is_any_record) {
        record_type = declared_type.item_type;
    }
    uint32_t variable_number = 0;
    for (sxml_ast_node_index variable =
             child_of(state, binding, SXML_AST_FIELD_VARIABLE);
         status == SXML_STATUS_OK && variable.value != 0;
         variable = next_of(state, variable)) {
        if (variable_number == UINT32_MAX - 1U) {
            return SXML_STATUS_LIMIT_EXCEEDED;
        }
        variable_number += 1;
        sxml_ir_atom value = {0};
        status = bind_destructured_part(
            state,
            (destructured_part){.frame = frame,
                                .variable = variable,
                                .variable_number = variable_number,
                                .is_last = next_of(state, variable).value == 0,
                                .record_type = record_type},
            &value);
        if (status == SXML_STATUS_OK) {
            status = sxml_xpath_lowerer_push_typed_variable(
                state, (sxml_xpath_lowering_typed_variable){.block = frame->block,
                                                            .variable = variable,
                                                            .value = value});
        }
    }
    return status;
}

static sxml_status continue_binding(sxml_xpath_lowering_machine *machine,
                                    sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    binding_locals *locals = frame->locals;
    switch (frame->step) {
    case SXML_LOWERING_BINDING_STEP_FROM_EXPRESSION: {
        const sxml_ast_node_index node = frame->node;
        frame->step = SXML_LOWERING_BINDING_STEP_BINDING;
        if (node_of(state, node)->kind == SXML_AST_KIND_FLWOR_EXPRESSION) {
            const sxml_ast_node_index clause =
                child_of(state, node, SXML_AST_FIELD_CLAUSE);
            locals->cursor = (binding_cursor){
                .clause = clause,
                .binding = child_of(state, clause, SXML_AST_FIELD_BINDING)};
            locals->result =
                child_of(state, child_of(state, node, SXML_AST_FIELD_RETURN),
                         SXML_AST_FIELD_VALUE);
            return SXML_STATUS_OK;
        }
        locals->cursor = (binding_cursor){
            .clause = {.value = 0},
            .binding = child_of(state, node, SXML_AST_FIELD_BINDING)};
        locals->result = child_of(state, node, SXML_AST_FIELD_CONDITION);
        locals->is_quantified = true;
        locals->quantifier =
            node_of(state, node)->detail.operator == SXML_AST_OPERATOR_EVERY
                ? SXML_IR_QUANTIFIER_EVERY
                : SXML_IR_QUANTIFIER_SOME;
        return SXML_STATUS_OK;
    }
    case SXML_LOWERING_BINDING_STEP_BINDING:
        return begin_binding(machine, frame);
    case SXML_LOWERING_BINDING_STEP_ITERATING_VALUE:
    case SXML_LOWERING_BINDING_STEP_ITERATING_SCORE:
    case SXML_LOWERING_BINDING_STEP_ITERATING_REST:
        return continue_iterating_binding(machine, frame);
    case SXML_LOWERING_BINDING_STEP_LET_VALUE: {
        frame->step = SXML_LOWERING_BINDING_STEP_LET_REST;
        locals->scope_mark = state->scope_entry_count;
        const sxml_status status =
            node_of(state, locals->cursor.binding)->kind ==
                    SXML_AST_KIND_LET_VALUE_BINDING
                ? sxml_xpath_lowerer_push_typed_variable(
                      state,
                      (sxml_xpath_lowering_typed_variable){
                          .block = frame->block,
                          .variable = child_of(state, locals->cursor.binding,
                                               SXML_AST_FIELD_VARIABLE),
                          .value = locals->value})
                : push_destructured_variables(state, frame);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return push_next_binding(machine, frame, frame->block);
    }
    case SXML_LOWERING_BINDING_STEP_LET_REST:
        state->scope_entry_count = locals->scope_mark;
        return sxml_xpath_lowering_finish_frame(machine, frame, locals->rest);
    default:
        return sxml_xpath_lowering_finish_frame(machine, frame, locals->rest);
    }
}

/* -------------------------------------------------- Other expressions */

/* "E1, E2, ..." (XPath 4.0, section 4.8.1), "[...]" and "array { ... }"
   (section 4.7.2): the atoms of the items or members. */
typedef struct atom_list_locals {
    /* The next child and its index. */
    sxml_ast_node_index child;
    size_t atom_index;
    size_t atom_count;
    /* atom_count atoms (owned memory 0). */
    sxml_ir_atom *atoms;
    sxml_ir_atom content;
} atom_list_locals;

static sxml_status continue_atom_list(sxml_xpath_lowering_machine *machine,
                                      sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    atom_list_locals *locals = frame->locals;
    const sxml_ast_kind kind = node_of(state, frame->node)->kind;
    const bool is_curly = kind == SXML_AST_KIND_CURLY_ARRAY_CONSTRUCTOR;
    if (frame->step == 0) {
        frame->step = 1;
        if (is_curly) {
            return sxml_xpath_lowering_call_atom(
                machine,
                (sxml_xpath_lowering_atom_call){.node = child_of(state, frame->node,
                                             SXML_AST_FIELD_CONTENT),
                            .block = frame->block,
                            .atom = &locals->content});
        }
        const sxml_ast_field field = kind == SXML_AST_KIND_SEQUENCE_EXPRESSION
                                         ? SXML_AST_FIELD_ITEM
                                         : SXML_AST_FIELD_MEMBER;
        locals->child = child_of(state, frame->node, field);
        for (sxml_ast_node_index child = locals->child; child.value != 0;
             child = next_of(state, child)) {
            locals->atom_count += 1;
        }
        const sxml_status status = sxml_xpath_lowering_allocate_owned(
            machine, frame,
            (sxml_xpath_lowering_owned_request){.memory_index = 0,
                            .scratch = {.element_count = locals->atom_count,
                                        .element_size = sizeof(sxml_ir_atom),
                                        .element_alignment = alignof(sxml_ir_atom)}});
        locals->atoms = frame->owned_memory[0];
        return status;
    }
    if (!is_curly && locals->child.value != 0) {
        const sxml_ast_node_index child = locals->child;
        locals->child = next_of(state, child);
        const size_t atom_index = locals->atom_index;
        locals->atom_index += 1;
        return sxml_xpath_lowering_call_atom(
            machine, (sxml_xpath_lowering_atom_call){
                         .node = child,
                         .block = frame->block,
                         .atom = &locals->atoms[atom_index]});
    }
    sxml_ir_atom_list atoms = {0};
    sxml_status status = sxml_ir_unit_add_atoms(
        state->unit,
        is_curly ? (sxml_ir_atom_view){.atoms = &locals->content, .atom_count = 1}
                 : (sxml_ir_atom_view){.atoms = locals->atoms,
                                       .atom_count = locals->atom_count},
        &atoms);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_ir_expression expression = {
        .expression_kind = SXML_IR_EXPRESSION_KIND_SEQUENCE, .sequence = atoms};
    if (kind != SXML_AST_KIND_SEQUENCE_EXPRESSION) {
        expression = (sxml_ir_expression){
            .expression_kind = SXML_IR_EXPRESSION_KIND_ARRAY_CONSTRUCTOR,
            .array_constructor = {.array_form = is_curly ? SXML_IR_ARRAY_FORM_CURLY
                                                         : SXML_IR_ARRAY_FORM_SQUARE,
                                  .members = atoms}};
    }
    sxml_ir_expression_index result = {0};
    status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){.node = frame->node,
                                                .expression = expression},
        &result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* "map { K: V, ... }" (XPath 4.0, section 4.7.1). */
typedef struct map_constructor_locals {
    /* The next entry and its index. */
    sxml_ast_node_index entry;
    size_t entry_index;
    size_t entry_count;
    /* entry_count entries (owned memory 0). */
    sxml_ir_map_entry *entries;
} map_constructor_locals;

static sxml_status continue_map_constructor(sxml_xpath_lowering_machine *machine,
                                            sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    map_constructor_locals *locals = frame->locals;
    switch (frame->step) {
    case 0: {
        frame->step = 1;
        locals->entry = child_of(state, frame->node, SXML_AST_FIELD_ENTRY);
        for (sxml_ast_node_index entry = locals->entry; entry.value != 0;
             entry = next_of(state, entry)) {
            locals->entry_count += 1;
        }
        const sxml_status status = sxml_xpath_lowering_allocate_owned(
            machine, frame,
            (sxml_xpath_lowering_owned_request){
                .memory_index = 0,
                .scratch = {.element_count = locals->entry_count,
                            .element_size = sizeof(sxml_ir_map_entry),
                            .element_alignment = alignof(sxml_ir_map_entry)}});
        locals->entries = frame->owned_memory[0];
        return status;
    }
    case 1:
        if (locals->entry.value != 0) {
            frame->step = 2;
            sxml_ir_map_entry *entry = &locals->entries[locals->entry_index];
            *entry = (sxml_ir_map_entry){{0}, {0}};
            return sxml_xpath_lowering_call_atom(
                machine,
                (sxml_xpath_lowering_atom_call){
                    .node = child_of(state, locals->entry, SXML_AST_FIELD_KEY),
                    .block = frame->block,
                    .atom = &entry->key});
        }
        break;
    default: {
        frame->step = 1;
        const sxml_ast_node_index value =
            child_of(state, locals->entry, SXML_AST_FIELD_VALUE);
        sxml_ir_map_entry *entry = &locals->entries[locals->entry_index];
        locals->entry = next_of(state, locals->entry);
        locals->entry_index += 1;
        if (value.value == 0) {
            return SXML_STATUS_OK;
        }
        return sxml_xpath_lowering_call_atom(
            machine, (sxml_xpath_lowering_atom_call){.node = value,
                                                     .block = frame->block,
                                                     .atom = &entry->value});
    }
    }
    sxml_ir_map_entry_list list = {0};
    sxml_status status = sxml_ir_unit_add_map_entries(
        state->unit,
        (sxml_ir_map_entry_view){.map_entries = locals->entries,
                                 .map_entry_count = locals->entry_count},
        &list);
    sxml_ir_expression_index result = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){
                .node = frame->node,
                .expression = {
                    .expression_kind = SXML_IR_EXPRESSION_KIND_MAP_CONSTRUCTOR,
                    .map_constructor = {.entries = list}}},
            &result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* A string template (XPath 4.0, section 4.9.3): its parts joined by
   "||", an enclosed expression's value by fn:string-join#2. */
typedef struct string_template_locals {
    /* The next part, and the one whose enclosed expression is lowered. */
    sxml_ast_node_index part;
    sxml_ast_node_index current_part;
    sxml_ir_atom result;
    bool has_result;
    sxml_ir_atom value;
    sxml_function_entry entry;
} string_template_locals;

/* Appends the atom of a part to the template's result. */
static sxml_status append_template_part(sxml_xpath_lowerer *state,
                                        sxml_xpath_lowering_frame *frame,
                                        sxml_ir_atom part_atom) {
    string_template_locals *locals = frame->locals;
    if (!locals->has_result) {
        locals->result = part_atom;
        locals->has_result = true;
        return SXML_STATUS_OK;
    }
    sxml_ir_expression_index concatenation = {0};
    sxml_status status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = locals->current_part,
            .expression = {
                .expression_kind = SXML_IR_EXPRESSION_KIND_BINARY,
                .binary = {.operator = SXML_IR_BINARY_OPERATOR_CONCATENATE,
                           .left_operand = locals->result,
                           .right_operand = part_atom}}},
        &concatenation);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowerer_bind_expression(
        state,
        (sxml_xpath_lowering_expression_in_block){.block = frame->block,
                                                  .expression = concatenation},
        &locals->result);
}

/* The enclosed expression's value joined with spaces, appended. */
static sxml_status append_joined_part(sxml_xpath_lowering_machine *machine,
                                      sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    string_template_locals *locals = frame->locals;
    call_argument arguments[2] = {{.is_placeholder = false, .atom = locals->value},
                                  {.is_placeholder = false, .atom = {0}}};
    sxml_status status = sxml_xpath_lowerer_add_string_constant(
        state, SXML_BYTE_VIEW_FROM_LITERAL(" "), &arguments[1].atom);
    sxml_ir_expression_index joined = {0};
    if (status == SXML_STATUS_OK) {
        const prepared_call call = {.node = locals->current_part,
                                    .entry = locals->entry,
                                    .arguments = arguments,
                                    .argument_count = 2,
                                    .placeholder_count = 0};
        status = emit_call(state,
                           (call_emission){.block = frame->block,
                                           .call = &call,
                                           .coerces_arguments = true},
                           &joined);
    }
    sxml_ir_atom part_atom = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = frame->block,
                                                      .expression = joined},
            &part_atom);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return append_template_part(state, frame, part_atom);
}

static sxml_status continue_string_template(sxml_xpath_lowering_machine *machine,
                                            sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    string_template_locals *locals = frame->locals;
    if (frame->step == 0) {
        frame->step = 1;
        locals->part = child_of(state, frame->node, SXML_AST_FIELD_PART);
    } else if (frame->step == 2) {
        frame->step = 1;
        const sxml_status status = append_joined_part(machine, frame);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    while (locals->part.value != 0) {
        const sxml_ast_node_index template_part = locals->part;
        locals->current_part = template_part;
        locals->part = next_of(state, template_part);
        sxml_status status = SXML_STATUS_OK;
        if (node_of(state, template_part)->kind ==
            SXML_AST_KIND_STRING_TEMPLATE_FIXED_PART) {
            sxml_ir_atom part_atom = {0};
            status = sxml_xpath_lowerer_add_string_constant(
                state, text_of(state, template_part), &part_atom);
            if (status == SXML_STATUS_OK) {
                status = append_template_part(state, frame, part_atom);
            }
            if (status != SXML_STATUS_OK) {
                return status;
            }
            continue;
        }
        /* XPath 4.0, section 4.9.3: an enclosed expression's value is
           atomized and joined with spaces. */
        status = find_builtin_function(
            state,
            (builtin_function_request){
                .node = template_part,
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("string-join"),
                .arity = 2},
            &locals->entry);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const sxml_ast_node_index enclosed =
            child_of(state, template_part, SXML_AST_FIELD_EXPRESSION);
        frame->step = 2;
        if (enclosed.value != 0) {
            return sxml_xpath_lowering_call_atom(
                machine,
                (sxml_xpath_lowering_atom_call){.node = enclosed,
                                                .block = frame->block,
                                                .atom = &locals->value});
        }
        sxml_ir_expression_index empty = {0};
        status = sxml_xpath_lowerer_add_empty_sequence(state, template_part, &empty);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowerer_bind_expression(
            state,
            (sxml_xpath_lowering_expression_in_block){.block = frame->block,
                                                      .expression = empty},
            &locals->value);
    }
    sxml_status status = SXML_STATUS_OK;
    if (!locals->has_result) {
        status = sxml_xpath_lowerer_add_string_constant(
            state, (sxml_byte_view){0}, &locals->result);
    }
    sxml_ir_expression_index result = {0};
    if (status == SXML_STATUS_OK) {
        status = add_atom_expression(
            state, (atom_at){.node = frame->node, .atom = locals->result}, &result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* A type test or cast: INSTANCE_OF, TREAT, CAST or CASTABLE. */
typedef struct typed_expression_locals {
    sxml_ir_atom value;
} typed_expression_locals;

static sxml_status continue_typed_expression(sxml_xpath_lowering_machine *machine,
                                             sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    typed_expression_locals *locals = frame->locals;
    const sxml_ast_node_index node = frame->node;
    if (frame->step == 0) {
        frame->step = 1;
        return sxml_xpath_lowering_call_atom(
            machine, (sxml_xpath_lowering_atom_call){
                         .node = child_of(state, node, SXML_AST_FIELD_VALUE),
                         .block = frame->block,
                         .atom = &locals->value});
    }
    const sxml_ast_node_index type_node = child_of(state, node, SXML_AST_FIELD_TYPE);
    sxml_ir_expression expression = {0};
    sxml_status status = SXML_STATUS_OK;
    switch ((uint32_t)node_of(state, node)->kind) {
    case SXML_AST_KIND_INSTANCE_OF_EXPRESSION:
    case SXML_AST_KIND_TREAT_EXPRESSION: {
        sxml_sequence_type sequence_type = {.item_type = {0}, .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
        status = sxml_xpath_lowerer_resolve_sequence_type(state, type_node,
                                                          &sequence_type);
        expression = (sxml_ir_expression){
            .expression_kind =
                node_of(state, node)->kind == SXML_AST_KIND_INSTANCE_OF_EXPRESSION
                    ? SXML_IR_EXPRESSION_KIND_INSTANCE_OF
                    : SXML_IR_EXPRESSION_KIND_TREAT,
            .type_test = {.value = locals->value, .sequence_type = sequence_type}};
        break;
    }
    default: {
        sxml_type_identifier target_type = {0};
        status = resolve_cast_target(state, type_node, &target_type);
        expression = (sxml_ir_expression){
            .expression_kind =
                node_of(state, node)->kind == SXML_AST_KIND_CAST_EXPRESSION
                    ? SXML_IR_EXPRESSION_KIND_CAST
                    : SXML_IR_EXPRESSION_KIND_CASTABLE,
            .cast = {.value = locals->value,
                     .target_type = target_type,
                     .allows_empty = (node_of(state, type_node)->flags &
                                      SXML_AST_FLAG_OPTIONAL) != 0}};
        qname_folding folding = {.is_folded = false};
        if (status == SXML_STATUS_OK &&
            expression.expression_kind == SXML_IR_EXPRESSION_KIND_CAST) {
            status = fold_qname_cast(state, &expression.cast, &folding);
        }
        if (status == SXML_STATUS_OK && !folding.is_folded) {
            status = add_cast_namespaces(state, &expression.cast);
        }
        if (folding.is_folded) {
            expression = (sxml_ir_expression){.expression_kind = SXML_IR_EXPRESSION_KIND_ATOM,
                                              .atom = folding.constant};
        }
        break;
    }
    }
    sxml_ir_expression_index result = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_add_expression(
            state,
            (sxml_xpath_lowering_expression_to_add){.node = node,
                                                    .expression = expression},
            &result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* "if (C) then T else E" (XPath 4.0, section 4.14.1). */
typedef struct if_locals {
    sxml_ir_atom condition;
    sxml_ir_expression_index then_branch;
    sxml_ir_expression_index else_branch;
} if_locals;

static sxml_status continue_if(sxml_xpath_lowering_machine *machine,
                               sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    if_locals *locals = frame->locals;
    const sxml_ast_node_index node = frame->node;
    switch (frame->step) {
    case 0:
        frame->step = 1;
        return sxml_xpath_lowering_call_atom(
            machine,
            (sxml_xpath_lowering_atom_call){
                .node = child_of(state, node, SXML_AST_FIELD_CONDITION),
                .block = frame->block,
                .atom = &locals->condition});
    case 1:
        frame->step = 2;
        return sxml_xpath_lowering_call_body(
            machine, child_of(state, node, SXML_AST_FIELD_THEN),
            &locals->then_branch);
    case 2: {
        frame->step = 3;
        const sxml_ast_node_index else_node =
            child_of(state, node, SXML_AST_FIELD_ELSE);
        if (else_node.value == 0) {
            return sxml_xpath_lowerer_add_empty_sequence(state, node,
                                                         &locals->else_branch);
        }
        return sxml_xpath_lowering_call_body(machine, else_node, &locals->else_branch);
    }
    default: {
        sxml_ir_expression_index result = {0};
        const sxml_status status = add_conditional(
            state,
            (conditional_request){.node = node,
                                  .condition = locals->condition,
                                  .then_branch = locals->then_branch,
                                  .else_branch = locals->else_branch},
            &result);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_xpath_lowering_finish_frame(machine, frame, result);
    }
    }
}

/* "-E" and "+E" (XPath 4.0, section 4.9). */
typedef struct unary_locals {
    sxml_ir_atom operand;
} unary_locals;

static sxml_status continue_unary(sxml_xpath_lowering_machine *machine,
                                  sxml_xpath_lowering_frame *frame) {
    sxml_xpath_lowerer *state = machine->state;
    unary_locals *locals = frame->locals;
    const sxml_ast_node_index node = frame->node;
    if (frame->step == 0) {
        frame->step = 1;
        return sxml_xpath_lowering_call_atom(
            machine, (sxml_xpath_lowering_atom_call){
                         .node = child_of(state, node, SXML_AST_FIELD_OPERAND),
                         .block = frame->block,
                         .atom = &locals->operand});
    }
    const bool is_minus =
        node_of(state, node)->detail.operator == SXML_AST_OPERATOR_MINUS;
    sxml_ir_expression_index result = {0};
    sxml_status status = SXML_STATUS_OK;
    if (state->static_context->has_xpath_1_compatibility_mode) {
        /* XPath 4.0, section 4.9: unary operators are arithmetic. */
        status = bind_compatible_operand(
            state,
            &(compatible_operation_request){.node = node,
                                            .block = frame->block,
                                            .operator = SXML_IR_BINARY_OPERATOR_SUBTRACT,
                                            .operands = {&locals->operand, NULL}},
            &locals->operand);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    status = sxml_xpath_lowerer_add_expression(
        state,
        (sxml_xpath_lowering_expression_to_add){
            .node = node,
            .expression = {.expression_kind = SXML_IR_EXPRESSION_KIND_UNARY,
                           .unary = {.operator = is_minus
                                                     ? SXML_IR_UNARY_OPERATOR_MINUS
                                                     : SXML_IR_UNARY_OPERATOR_PLUS,
                                     .operand = locals->operand}}},
        &result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xpath_lowering_finish_frame(machine, frame, result);
}

/* --------------------------------------------------- Dispatch and run */

static bool procedure_of(sxml_ast_kind kind, lowering_procedure *procedure) {
    if (chain_field(kind) != SXML_AST_FIELD_NONE) {
        *procedure = SXML_LOWERING_PROCEDURE_CHAIN;
        return true;
    }
    switch ((uint32_t)kind) {
    case SXML_AST_KIND_SEQUENCE_EXPRESSION:
    case SXML_AST_KIND_SQUARE_ARRAY_CONSTRUCTOR:
    case SXML_AST_KIND_CURLY_ARRAY_CONSTRUCTOR:
        *procedure = SXML_LOWERING_PROCEDURE_ATOM_LIST;
        return true;
    case SXML_AST_KIND_FLWOR_EXPRESSION:
    case SXML_AST_KIND_QUANTIFIED_EXPRESSION:
        *procedure = SXML_LOWERING_PROCEDURE_BINDING;
        return true;
    case SXML_AST_KIND_IF_EXPRESSION:
        *procedure = SXML_LOWERING_PROCEDURE_IF;
        return true;
    case SXML_AST_KIND_INSTANCE_OF_EXPRESSION:
    case SXML_AST_KIND_TREAT_EXPRESSION:
    case SXML_AST_KIND_CAST_EXPRESSION:
    case SXML_AST_KIND_CASTABLE_EXPRESSION:
        *procedure = SXML_LOWERING_PROCEDURE_TYPED_EXPRESSION;
        return true;
    case SXML_AST_KIND_UNARY_EXPRESSION:
        *procedure = SXML_LOWERING_PROCEDURE_UNARY;
        return true;
    case SXML_AST_KIND_ABSOLUTE_PATH_EXPRESSION:
        *procedure = SXML_LOWERING_PROCEDURE_ABSOLUTE_PATH;
        return true;
    case SXML_AST_KIND_AXIS_STEP:
        *procedure = SXML_LOWERING_PROCEDURE_AXIS_STEP;
        return true;
    case SXML_AST_KIND_UNARY_LOOKUP:
        *procedure = SXML_LOWERING_PROCEDURE_LOOKUP;
        return true;
    case SXML_AST_KIND_FUNCTION_CALL:
        *procedure = SXML_LOWERING_PROCEDURE_FUNCTION_CALL;
        return true;
    case SXML_AST_KIND_INLINE_FUNCTION_EXPRESSION:
        *procedure = SXML_LOWERING_PROCEDURE_INLINE_FUNCTION;
        return true;
    case SXML_AST_KIND_MAP_CONSTRUCTOR:
        *procedure = SXML_LOWERING_PROCEDURE_MAP_CONSTRUCTOR;
        return true;
    case SXML_AST_KIND_STRING_TEMPLATE:
        *procedure = SXML_LOWERING_PROCEDURE_STRING_TEMPLATE;
        return true;
    default:
        return false;
    }
}

static sxml_status
lower_leaf_expression(sxml_xpath_lowerer *state,
                      sxml_xpath_lowering_node_in_block request,
                      sxml_ir_expression_index *expression) {
    const sxml_ast_node_index node = request.node;
    const sxml_ast_kind kind = node_of(state, node)->kind;
    if (is_atom_kind(kind)) {
        return lower_atom_expression(state, request, expression);
    }
    switch ((uint32_t)kind) {
    case SXML_AST_KIND_PARENTHESIZED_EXPRESSION:
    case SXML_AST_KIND_ENCLOSED_EXPRESSION:
        /* "()" (sxml_xpath_lowering_call_expression lowers the inner expression
         * of others). */
        return sxml_xpath_lowerer_add_empty_sequence(state, node, expression);
    case SXML_AST_KIND_CONTEXT_VALUE_REFERENCE:
        return lower_context_value(state, request, expression);
    case SXML_AST_KIND_NAMED_FUNCTION_REFERENCE:
        return lower_named_function_reference(state, request, expression);
    case SXML_AST_KIND_BOOLEAN_CONSTANT:
        return add_shared_constant_expression(
            state,
            (shared_constant_at){
                .node = node,
                .which = (node_of(state, node)->flags & SXML_AST_FLAG_TRUE) != 0
                             ? SXML_LOWERING_SHARED_CONSTANT_TRUE
                             : SXML_LOWERING_SHARED_CONSTANT_FALSE},
            expression);
    default:
        return sxml_xpath_lowerer_report_unsupported(
            state, node,
            SXML_BYTE_VIEW_FROM_LITERAL(
                "this construct is not lowered yet"));
    }
}

/* The core procedures, one per lowering_procedure. */
static const sxml_xpath_lowering_procedure core_procedures[] = {
    [SXML_LOWERING_PROCEDURE_CHAIN] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("chain"),
        .step = continue_chain,
        .locals_size = sizeof(chain_locals)},
    [SXML_LOWERING_PROCEDURE_BOOLEAN_LINK] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("boolean link"),
        .step = continue_boolean_link,
        .locals_size = sizeof(boolean_link_locals)},
    [SXML_LOWERING_PROCEDURE_OTHERWISE_LINK] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("otherwise link"),
        .step = continue_otherwise_link,
        .locals_size = sizeof(otherwise_link_locals)},
    [SXML_LOWERING_PROCEDURE_BINARY_LINK] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("binary link"),
        .step = continue_binary_link,
        .locals_size = sizeof(binary_link_locals)},
    [SXML_LOWERING_PROCEDURE_PIPELINE_LINK] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("pipeline link"),
        .step = continue_pipeline_link,
        .locals_size = sizeof(pipeline_link_locals)},
    [SXML_LOWERING_PROCEDURE_SIMPLE_MAP_LINK] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("simple map link"),
        .step = continue_simple_map_link,
        .locals_size = sizeof(simple_map_link_locals)},
    [SXML_LOWERING_PROCEDURE_ARROW_MAP] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("arrow map"),
        .step = continue_arrow_map,
        .locals_size = sizeof(arrow_map_locals)},
    [SXML_LOWERING_PROCEDURE_BUT_WITH_LINK] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("but with link"),
        .step = continue_but_with_link,
        .locals_size = sizeof(but_with_link_locals)},
    [SXML_LOWERING_PROCEDURE_METHOD_CALL_LINK] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("method call link"),
        .step = continue_method_call_link,
        .locals_size = sizeof(method_call_link_locals)},
    [SXML_LOWERING_PROCEDURE_PATH_MAP] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("path map"),
        .step = continue_path_map,
        .locals_size = sizeof(path_map_locals)},
    [SXML_LOWERING_PROCEDURE_FILTER] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("filter"),
        .step = continue_filter,
        .locals_size = sizeof(filter_locals)},
    [SXML_LOWERING_PROCEDURE_AXIS_STEP] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("axis step"),
        .step = continue_axis_step,
        .locals_size = sizeof(axis_step_locals)},
    [SXML_LOWERING_PROCEDURE_ABSOLUTE_PATH] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("absolute path"),
        .step = continue_absolute_path,
        .locals_size = sizeof(absolute_path_locals)},
    [SXML_LOWERING_PROCEDURE_LOOKUP] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("lookup"),
        .step = continue_lookup,
        .locals_size = sizeof(lookup_locals)},
    [SXML_LOWERING_PROCEDURE_FOCUSED_BODY] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("focused body"),
        .step = continue_focused_body,
        .locals_size = sizeof(focused_body_locals)},
    [SXML_LOWERING_PROCEDURE_FUNCTION_CALL] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("function call"),
        .step = continue_function_call,
        .locals_size = sizeof(function_call_locals)},
    [SXML_LOWERING_PROCEDURE_DYNAMIC_CALL] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("dynamic call"),
        .step = continue_dynamic_call,
        .locals_size = sizeof(dynamic_call_locals)},
    [SXML_LOWERING_PROCEDURE_INLINE_FUNCTION] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("inline function"),
        .step = continue_inline_function,
        .locals_size = sizeof(inline_function_locals)},
    [SXML_LOWERING_PROCEDURE_BINDING] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("binding"),
        .step = continue_binding,
        .locals_size = sizeof(binding_locals)},
    [SXML_LOWERING_PROCEDURE_ATOM_LIST] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("atom list"),
        .step = continue_atom_list,
        .locals_size = sizeof(atom_list_locals)},
    [SXML_LOWERING_PROCEDURE_MAP_CONSTRUCTOR] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("map constructor"),
        .step = continue_map_constructor,
        .locals_size = sizeof(map_constructor_locals)},
    [SXML_LOWERING_PROCEDURE_STRING_TEMPLATE] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("string template"),
        .step = continue_string_template,
        .locals_size = sizeof(string_template_locals)},
    [SXML_LOWERING_PROCEDURE_TYPED_EXPRESSION] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("typed expression"),
        .step = continue_typed_expression,
        .locals_size = sizeof(typed_expression_locals)},
    [SXML_LOWERING_PROCEDURE_IF] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("if"),
        .step = continue_if,
        .locals_size = sizeof(if_locals)},
    [SXML_LOWERING_PROCEDURE_UNARY] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("unary"),
        .step = continue_unary,
        .locals_size = sizeof(unary_locals)},
    [SXML_LOWERING_PROCEDURE_EMBEDDED] = {
        .procedure_name = SXML_BYTE_VIEW_INITIALIZER("embedded"),
        .step = continue_embedded,
        .locals_size = sizeof(embedded_locals)},
};

static const sxml_xpath_lowering_procedure *core_procedure(
    lowering_procedure procedure) {
    return &core_procedures[procedure];
}

/* Runs one step of frame: the procedure's step function, which returns
   to the machine's loop (D71: no step runs the machine again). */
static sxml_status continue_frame(sxml_xpath_lowering_machine *machine,
                                  sxml_xpath_lowering_frame *frame) {
    return frame->procedure->step(machine, frame);
}

/* Runs the machine, after a first call whose status is status, until no
   frame is left or a step fails; then pops every frame. */
static sxml_status run_machine(sxml_xpath_lowering_machine *machine, sxml_status status) {
    while (status == SXML_STATUS_OK && machine->top != NULL) {
        sxml_xpath_lowering_frame *frame = machine->top;
        if (frame->is_finished) {
            pop_frame(machine);
            continue;
        }
        status = continue_frame(machine, frame);
    }
    while (machine->top != NULL) {
        pop_frame(machine);
    }
    return status;
}

/* Runs a machine of lowerer started by start_status, refusing to run one
   while another of the same lowerer runs: a step that ran a machine would
   be C recursion through the step pointers (D71), which the call-cycle
   check cannot see, so it is an error of the caller (D161). */
static sxml_status run_outermost_machine(sxml_xpath_lowering_machine *machine,
                                         sxml_status start_status) {
    sxml_xpath_lowerer *lowerer = machine->state;
    lowerer->is_running = true;
    const sxml_status status = run_machine(machine, start_status);
    lowerer->is_running = false;
    return status;
}

sxml_status sxml_xpath_lowerer_run_procedure(
    sxml_xpath_lowerer *lowerer, const sxml_xpath_lowering_procedure_call *call) {
    if (lowerer->is_running) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_xpath_lowering_machine machine = {.state = lowerer, .top = NULL};
    sxml_xpath_lowering_frame *frame = NULL;
    return run_outermost_machine(&machine,
                                 sxml_xpath_lowering_push_procedure(&machine, call, &frame));
}

sxml_status sxml_xpath_lowerer_lower_embedded(
    sxml_xpath_lowerer *lowerer, const sxml_xpath_lowering_embedding *embedding,
    sxml_ir_expression_index *expression) {
    if (lowerer->is_running) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_xpath_lowering_machine machine = {.state = lowerer, .top = NULL};
    return run_outermost_machine(
        &machine, sxml_xpath_lowering_call_embedded(
                      &machine, &(sxml_xpath_lowering_embedded_call){
                                    .embedding = *embedding,
                                    .block = NULL,
                                    .is_body = true,
                                    .destination = {.expression = expression}}));
}

/* --------------------------------------------------------- Entry points */

/* Checks the namespace bindings of the static context against the rules
   of sxml_static_context_configuration. */
static sxml_status check_namespace_bindings(const sxml_xpath_static_context *context) {
    if (context->item_heap == NULL || sxml_allocator_is_null(context->allocator)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_name_pool *name_pool = sxml_item_heap_get_name_pool(context->item_heap);
    const sxml_namespace_binding_view bindings = context->namespace_bindings;
    for (size_t binding_index = 0;
         binding_index < bindings.namespace_binding_count; binding_index += 1) {
        const sxml_namespace_binding *binding =
            &bindings.namespace_bindings[binding_index];
        sxml_byte_view prefix = {0};
        /* A prefix bound to no namespace is undeclared (an XQuery namespace
           declaration with an empty URI, D135). */
        if (sxml_name_pool_get_namespace_prefix(name_pool,
                                                binding->namespace_prefix,
                                                &prefix) != SXML_STATUS_OK ||
            sxml_byte_view_equals(prefix, SXML_BYTE_VIEW_FROM_LITERAL("xml"))) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        for (size_t earlier_index = 0; earlier_index < binding_index;
             earlier_index += 1) {
            if (bindings.namespace_bindings[earlier_index].namespace_prefix.index ==
                binding->namespace_prefix.index) {
                return SXML_STATUS_INVALID_ARGUMENT;
            }
        }
    }
    return SXML_STATUS_OK;
}

/* Checks that no two of declarations have one name. */
static sxml_status check_variable_declarations(sxml_variable_declaration_view declarations) {
    for (size_t declaration_index = 0;
         declaration_index < declarations.variable_declaration_count;
         declaration_index += 1) {
        for (size_t earlier_index = 0; earlier_index < declaration_index;
             earlier_index += 1) {
            if (declarations.variable_declarations[earlier_index]
                    .variable_name.index ==
                declarations.variable_declarations[declaration_index]
                    .variable_name.index) {
                return SXML_STATUS_INVALID_ARGUMENT;
            }
        }
    }
    return SXML_STATUS_OK;
}

/* Checks the static context against the rules of
   sxml_static_context_configuration. */
static sxml_status check_static_context(const sxml_xpath_static_context *context) {
    const sxml_status status = check_namespace_bindings(context);
    return status == SXML_STATUS_OK ? check_variable_declarations(context->variable_declarations)
                                    : status;
}

/* check_static_context for an embedding's context; its declarations only
   when they are not the view checked last (lowerer->checked_declarations). */
static sxml_status check_embedded_static_context(sxml_xpath_lowerer *lowerer,
                                                 const sxml_xpath_static_context *context) {
    sxml_status status = check_namespace_bindings(context);
    const sxml_variable_declaration_view declarations = context->variable_declarations;
    const sxml_variable_declaration_view checked = lowerer->checked_declarations;
    if (status != SXML_STATUS_OK || declarations.variable_declaration_count == 0 ||
        (declarations.variable_declarations == checked.variable_declarations &&
         declarations.variable_declaration_count == checked.variable_declaration_count)) {
        return status;
    }
    status = check_variable_declarations(declarations);
    if (status == SXML_STATUS_OK) {
        lowerer->checked_declarations = declarations;
    }
    return status;
}

/* Lowers embedding's AST as the main function of the unit, after the
   global variables of the static context (D63). */
static sxml_status lower_main_function(sxml_xpath_lowerer *state,
                                       sxml_xpath_lowering_embedding embedding) {
    /* The main function's span is the whole expression's. */
    state->ast = embedding.ast;
    const sxml_variable_declaration_view declarations =
        state->static_context->variable_declarations;
    sxml_status status = SXML_STATUS_OK;
    for (size_t declaration_index = 0;
         status == SXML_STATUS_OK &&
         declaration_index < declarations.variable_declaration_count;
         declaration_index += 1) {
        const sxml_variable_declaration *declaration =
            &declarations.variable_declarations[declaration_index];
        sxml_ir_global_index global = {0};
        status = sxml_ir_unit_add_global_variable(
            state->unit,
            &(sxml_ir_global_variable){.variable_name = declaration->variable_name,
                                       .declared_type = declaration->declared_type,
                                       .initializer = {.value = 0}},
            &global);
    }
    /* The main function: no parameters, any result. */
    sxml_type_identifier signature = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_lowerer_register_signature(
            state,
            (sxml_xpath_lowering_signature_request){
                .parameter_types = {.sequence_types = NULL,
                                    .sequence_type_count = 0},
                .result_type = {.item_type =
                                    sxml_builtin_type_identifier(SXML_TYPE_ITEM),
                                .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}},
            &signature);
    }
    sxml_ir_function_index main_function = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_function(
            state->unit,
            &(sxml_ir_function){.signature = signature,
                                .source_span = span_of(state, state->ast->root)},
            &main_function);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_xpath_lowering_function_frame frame = {
        .function = {.function_index = main_function,
                     .function_level = 0,
                     .slot_count = 0,
                     .captures = NULL,
                     .capture_count = 0},
        .focus = {.kind = SXML_XPATH_LOWERING_FOCUS_KIND_SLOTS},
    };
    sxml_xpath_lowerer_enter_function(state, &frame);
    sxml_ir_expression_index body = {0};
    status = sxml_xpath_lowerer_lower_embedded(state, &embedding, &body);
    sxml_xpath_lowerer_leave_function(state, &frame);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_ir_function_replacement replacement = {
        .index = main_function,
        .function = *sxml_ir_unit_get_function(state->unit, main_function)};
    replacement.function.body = body;
    replacement.function.slot_count = frame.function.slot_count;
    replacement.function.focus = frame.focus.slots;
    return sxml_ir_unit_replace_function(state->unit, &replacement);
}

/* ---------------------------------------------------------- The lowerer */

sxml_status sxml_xpath_lowerer_memory_requirements(
    const sxml_xpath_lowerer_configuration *configuration,
    sxml_memory_requirements *requirements) {
    if (configuration == NULL || configuration->static_context == NULL ||
        configuration->unit == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    switch ((uint32_t)configuration->language) {
    case 0:
    case SXML_LANGUAGE_XPATH:
    case SXML_LANGUAGE_XQUERY:
    case SXML_LANGUAGE_XSLT:
        break;
    default:
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *requirements = (sxml_memory_requirements){
        .byte_count = sizeof(sxml_xpath_lowerer),
        .alignment = alignof(sxml_xpath_lowerer)};
    return SXML_STATUS_OK;
}

sxml_status sxml_xpath_lowerer_initialize(
    sxml_memory_view memory, const sxml_xpath_lowerer_configuration *configuration,
    sxml_xpath_lowerer **lowerer) {
    sxml_memory_requirements requirements = {.byte_count = 0, .alignment = 1};
    sxml_status status =
        sxml_xpath_lowerer_memory_requirements(configuration, &requirements);
    if (status == SXML_STATUS_OK) {
        status = sxml_memory_view_check_requirements(memory, requirements);
    }
    const sxml_xpath_static_context *context =
        status == SXML_STATUS_OK ? configuration->static_context : NULL;
    if (status == SXML_STATUS_OK) {
        status = check_static_context(context);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    /* sxml_memory_view_check_requirements has checked size and
       alignment. */
    void *placement = memory.bytes;
    sxml_xpath_lowerer *new_lowerer = placement;
    *new_lowerer = (sxml_xpath_lowerer){
        .ast = NULL,
        .static_context = context,
        .error_record = configuration->error_record,
        .unit = configuration->unit,
        .allocator = context->allocator,
        .owning_allocator = {.state = NULL, .operations = NULL},
        .name_pool = sxml_item_heap_get_name_pool(context->item_heap),
        .type_registry = sxml_item_heap_get_type_registry(context->item_heap),
        .item_heap = context->item_heap,
        .language = configuration->language == 0 ? SXML_LANGUAGE_XPATH
                                                 : configuration->language,
        .parts = configuration->parts.parts == NULL ? *sxml_xpath_lowering_xpath_parts()
                                                    : configuration->parts,
        .function = NULL,
        .is_running = false,
        .overrides = {.overrides = NULL, .override_count = 0},
        .depth = 0,
        .maximum_depth = configuration->maximum_expression_depth == 0
                             ? SXML_XPATH_DEFAULT_MAXIMUM_EXPRESSION_DEPTH
                             : configuration->maximum_expression_depth,
    };
    *lowerer = new_lowerer;
    return SXML_STATUS_OK;
}

void sxml_xpath_lowerer_finalize(sxml_xpath_lowerer *lowerer) {
    if (lowerer == NULL) {
        return;
    }
    sxml_xpath_lowerer_release_scratch(lowerer, lowerer->scope_entries);
    sxml_xpath_lowerer_release_scratch(lowerer, lowerer->has_variable_reference);
    lowerer->scope_entries = NULL;
    lowerer->scope_entry_count = 0;
    lowerer->scope_entry_capacity = 0;
    lowerer->has_variable_reference = NULL;
}

sxml_status sxml_xpath_lowerer_create(
    sxml_allocator allocator, const sxml_xpath_lowerer_configuration *configuration,
    sxml_xpath_lowerer **lowerer) {
    sxml_memory_requirements requirements = {.byte_count = 0, .alignment = 1};
    sxml_status status =
        sxml_xpath_lowerer_memory_requirements(configuration, &requirements);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    void *memory = NULL;
    status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = requirements.byte_count,
                                  .alignment = requirements.alignment},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_xpath_lowerer *new_lowerer = NULL;
    status = sxml_xpath_lowerer_initialize(
        (sxml_memory_view){.bytes = memory, .byte_count = requirements.byte_count},
        configuration, &new_lowerer);
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(allocator, memory);
        return status;
    }
    new_lowerer->owning_allocator = allocator;
    *lowerer = new_lowerer;
    return SXML_STATUS_OK;
}

void sxml_xpath_lowerer_destroy(sxml_xpath_lowerer *lowerer) {
    if (lowerer == NULL) {
        return;
    }
    /* Finalizing may not touch the lowerer afterwards, so keep the
       allocator. */
    const sxml_allocator owning_allocator = lowerer->owning_allocator;
    sxml_xpath_lowerer_finalize(lowerer);
    sxml_allocator_release(owning_allocator, lowerer);
}

/* ------------------------------------------------------- XPath entries */

sxml_status sxml_xpath_lower(const sxml_xpath_lowering_request *request,
                             sxml_ir_unit **unit) {
    if (request == NULL || request->ast == NULL ||
        request->static_context == NULL ||
        sxml_ast_get_node(request->ast, request->ast->root)->kind !=
            SXML_AST_KIND_XPATH) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_xpath_static_context *context = request->static_context;
    sxml_status status = check_static_context(context);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_ir_unit *new_unit = NULL;
    status = sxml_ir_unit_create(
        context->allocator,
        &(sxml_ir_unit_configuration){
            .allocator = context->allocator,
            .item_heap = context->item_heap,
            .source_name = request->ast->source_name,
            .maximum_expression_count = request->maximum_expression_count,
            .evaluator_parts = sxml_evaluator_xpath_parts()},
        &new_unit);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    /* A plain struct on the stack is memory of the lowerer's size and
       alignment. */
    sxml_xpath_lowerer storage;
    sxml_xpath_lowerer *lowerer = NULL;
    status = sxml_xpath_lowerer_initialize(
        (sxml_memory_view){.bytes = (uint8_t *)&storage,
                           .byte_count = sizeof(storage)},
        &(sxml_xpath_lowerer_configuration){
            .static_context = context,
            .unit = new_unit,
            .language = SXML_LANGUAGE_XPATH,
            .parts = *sxml_xpath_lowering_xpath_parts(),
            .maximum_expression_depth = request->maximum_expression_depth,
            .error_record = request->error_record},
        &lowerer);
    if (status == SXML_STATUS_OK) {
        status = lower_main_function(
            lowerer, (sxml_xpath_lowering_embedding){.ast = request->ast,
                                                     .node = {.value = 0},
                                                     .static_context = NULL,
                                                     .focus = NULL});
        sxml_xpath_lowerer_finalize(lowerer);
    }
    if (status == SXML_STATUS_OK) {
        /* For casts to xs:QName at run time (D84). */
        sxml_xpath_namespace_collection namespaces = {.bindings = NULL,
                                                      .binding_count = 0};
        status = sxml_xpath_collect_namespaces(request->ast, context, &namespaces);
        if (status == SXML_STATUS_OK) {
            status = sxml_ir_unit_set_static_namespaces(
                new_unit,
                (sxml_namespace_binding_view){.namespace_bindings = namespaces.bindings,
                                              .namespace_binding_count =
                                                  namespaces.binding_count});
            if (namespaces.bindings != NULL) {
                sxml_allocator_release(context->allocator, namespaces.bindings);
            }
        }
    }
    if (status == SXML_STATUS_OK) {
        /* Lexical: functions of the unit see it wherever they are called
           (XPath 4.0, section 2.2.1; D91). */
        status = sxml_ir_unit_set_static_base_uri(new_unit, context->static_base_uri);
    }
    if (status == SXML_STATUS_OK) {
        /* Decimal formats and collations are lexical too (D131). */
        status = sxml_ir_unit_set_static_context(new_unit, &context->unit_static_context);
    }
    if (status != SXML_STATUS_OK) {
        sxml_ir_unit_release(new_unit);
        return status;
    }
    *unit = new_unit;
    return SXML_STATUS_OK;
}

/* The text of a declaration's child field. */
typedef struct declaration_field {
    const sxml_ast *ast;
    sxml_ast_node_index declaration;
    sxml_ast_field field;
} declaration_field;

static sxml_byte_view declaration_text(declaration_field request) {
    const sxml_ast_node_index child = sxml_ast_find_child(
        request.ast,
        (sxml_ast_child_query){.parent = request.declaration, .field = request.field});
    const sxml_ast_node *node = sxml_ast_get_node(request.ast, child);
    return sxml_ast_get_text(request.ast, node->kind == SXML_AST_KIND_STRING_LITERAL
                                              ? node->payload.text
                                              : node->payload.name.local_name);
}

/* The namespace declarations of an XPath expression (XPath 4.0, A.1,
   with the rules of XQuery 4.0, 5.13): XQST0033 for a prefix declared
   twice, XQST0070 for the prefixes xml and xmlns and for the XML
   namespaces bound to another prefix. */
static sxml_status check_namespace_declarations(const sxml_ast *ast,
                                                sxml_error_record *error_record) {
    static const sxml_byte_view xml_namespace =
        SXML_BYTE_VIEW_INITIALIZER("http://www.w3.org/XML/1998/namespace");
    static const sxml_byte_view xmlns_namespace =
        SXML_BYTE_VIEW_INITIALIZER("http://www.w3.org/2000/xmlns/");
    for (sxml_ast_node_index declaration = sxml_ast_find_child(
             ast, (sxml_ast_child_query){.parent = ast->root,
                                         .field = SXML_AST_FIELD_DECLARATION});
         declaration.value != 0;
         declaration = sxml_ast_find_next_with_same_field(ast, declaration)) {
        if (sxml_ast_get_node(ast, declaration)->kind != SXML_AST_KIND_NAMESPACE_DECLARATION) {
            continue;
        }
        const sxml_byte_view prefix = declaration_text(
            (declaration_field){.ast = ast, .declaration = declaration,
                                .field = SXML_AST_FIELD_PREFIX});
        const sxml_byte_view uri = declaration_text(
            (declaration_field){.ast = ast, .declaration = declaration,
                                .field = SXML_AST_FIELD_URI});
        sxml_xpath_static_error error = {.ast = ast, .node = declaration};
        if (sxml_byte_view_equals(prefix, SXML_BYTE_VIEW_FROM_LITERAL("xml")) ||
            sxml_byte_view_equals(prefix, SXML_BYTE_VIEW_FROM_LITERAL("xmlns"))) {
            error.code_local_name = SXML_BYTE_VIEW_FROM_LITERAL("XQST0070");
            error.description =
                SXML_BYTE_VIEW_FROM_LITERAL("The prefixes xml and xmlns cannot be declared");
        } else if (sxml_byte_view_equals(uri, xml_namespace) ||
                   sxml_byte_view_equals(uri, xmlns_namespace)) {
            error.code_local_name = SXML_BYTE_VIEW_FROM_LITERAL("XQST0070");
            error.description =
                SXML_BYTE_VIEW_FROM_LITERAL("The XML namespaces cannot be bound to a prefix");
        }
        for (sxml_ast_node_index earlier = sxml_ast_find_child(
                 ast, (sxml_ast_child_query){.parent = ast->root,
                                             .field = SXML_AST_FIELD_DECLARATION});
             error.code_local_name.byte_count == 0 && earlier.value != declaration.value;
             earlier = sxml_ast_find_next_with_same_field(ast, earlier)) {
            if (sxml_ast_get_node(ast, earlier)->kind == SXML_AST_KIND_NAMESPACE_DECLARATION &&
                sxml_byte_view_equals(
                    prefix, declaration_text((declaration_field){
                                .ast = ast, .declaration = earlier,
                                .field = SXML_AST_FIELD_PREFIX}))) {
                error.code_local_name = SXML_BYTE_VIEW_FROM_LITERAL("XQST0033");
                error.description =
                    SXML_BYTE_VIEW_FROM_LITERAL("A namespace prefix is declared twice");
            }
        }
        if (error.code_local_name.byte_count != 0) {
            return sxml_xpath_report_static_error(&error, error_record);
        }
    }
    return SXML_STATUS_OK;
}

sxml_status sxml_xpath_compile(const sxml_xpath_compile_request *request,
                               sxml_ir_unit **unit) {
    if (request == NULL || request->static_context == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    /* XQuery and XPath Full Text 3.0 (Appendix B; D235): with the optional
       feature full-text, XPath parses with grammars/xpath_full_text and
       the feature's static rules run; without it, grammars/xpath has no
       Full Text syntax, so it is XPST0003 there (D162). */
    const sxml_full_text_operations *full_text = sxml_processor_find_optional_feature(
        request->static_context->processor, SXML_OPTIONAL_FEATURE_KIND_FULL_TEXT);
    const sxml_ast_build_request build_request = {
        .expression_text = request->expression_text,
        .source_name = request->source_name,
        .allocator = request->static_context->allocator,
        .maximum_expression_depth = request->maximum_expression_depth,
        .error_record = request->error_record};
    sxml_ast *ast = NULL;
    sxml_status status =
        full_text == NULL
            ? sxml_xpath_build_ast(&build_request, &ast)
            : sxml_ast_build_with_parser_part(&build_request, full_text->xpath_parser_part, &ast);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (full_text != NULL) {
        status = full_text->check_rules(&(sxml_xquery_full_text_rules_request){
            .ast = ast,
            .processor = request->static_context->processor,
            .error_record = request->error_record});
        if (status != SXML_STATUS_OK) {
            sxml_ast_destroy(ast);
            return status;
        }
    }
    status = check_namespace_declarations(ast, request->error_record);
    if (status != SXML_STATUS_OK) {
        sxml_ast_destroy(ast);
        return status;
    }
    sxml_ir_unit *new_unit = NULL;
    status = sxml_xpath_lower(
        &(sxml_xpath_lowering_request){
            .ast = ast,
            .static_context = request->static_context,
            .maximum_expression_count = request->maximum_expression_count,
            .maximum_expression_depth = request->maximum_expression_depth,
            .error_record = request->error_record},
        &new_unit);
    sxml_ast_destroy(ast);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_diagnostic diagnostic = {0};
    status = sxml_ir_run_passes(&(sxml_ir_pass_list_request){
        .pass_request = {.unit = new_unit,
                         .type_registry = sxml_item_heap_get_type_registry(
                             request->static_context->item_heap),
                         .error_record = request->error_record,
                         .diagnostic = &diagnostic},
        .passes = sxml_ir_standard_passes,
        .verifies_after_each_pass = false});
    if (status != SXML_STATUS_OK) {
        if (status == SXML_STATUS_INVALID_ARGUMENT &&
            request->error_record != NULL) {
            request->error_record->diagnostic = diagnostic;
        }
        sxml_ir_unit_release(new_unit);
        return status;
    }
    sxml_ir_unit_seal(new_unit);
    status = sxml_ir_compile_register_plan(new_unit);
    if (status != SXML_STATUS_OK) {
        sxml_ir_unit_release(new_unit);
        return status;
    }
    *unit = new_unit;
    return SXML_STATUS_OK;
}
