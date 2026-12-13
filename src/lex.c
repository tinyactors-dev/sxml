/*
 * Compiled multi-mode byte-equivalence-class DFA lexer (D339,
 * src/lex_internal.h).
 *
 * Compiles each mode's regex rules into a single Thompson NFA (zero C
 * recursion, D71), partitions the 256-byte alphabet into minimal
 * equivalence classes, and runs subset construction with dual start states
 * when beginning-of-line (bol) rules are present.
 */
#include "lex_internal.h"

#include "memory_internal.h"

#include <stdalign.h>
#include <string.h>

enum {
    SXML_LEX_MAXIMUM_NFA_STATES = 8192U,
    SXML_LEX_MAXIMUM_DFA_STATES = 16384U,
    SXML_LEX_MAXIMUM_REPEAT_COUNT = 256U,
    SXML_LEX_MAXIMUM_GROUP_DEPTH = 256U,
    SXML_LEX_MAXIMUM_CLASS_RANGES = 512U,
};

static const uint32_t lex_no_state = UINT32_MAX;
static const uint32_t lex_no_rule = UINT32_MAX;

/* ----------------------------------------------------- Byte bitmap helpers */

typedef struct lex_byte_set {
    uint64_t words[4];
} lex_byte_set;

static void lex_byte_set_add_byte(lex_byte_set *set, uint8_t byte_value) {
    set->words[byte_value >> 6U] |= UINT64_C(1) << (byte_value & 63U);
}

static void lex_byte_set_add_range(lex_byte_set *set, uint8_t low_byte,
                                   uint8_t high_byte) {
    for (uint32_t value = low_byte; value <= high_byte; value += 1U) {
        lex_byte_set_add_byte(set, (uint8_t)value);
    }
}

static bool lex_byte_set_contains(const lex_byte_set *set, uint8_t byte_value) {
    return (set->words[byte_value >> 6U] &
            (UINT64_C(1) << (byte_value & 63U))) != 0;
}

static bool lex_byte_set_is_empty(const lex_byte_set *set) {
    return (set->words[0] | set->words[1] | set->words[2] | set->words[3]) == 0;
}

/* ---------------------------------------------------- UTF-8 codepoint IO */

typedef struct lex_utf8_step {
    uint32_t codepoint;
    size_t byte_length;
} lex_utf8_step;

static bool lex_decode_utf8(sxml_byte_view text, size_t offset,
                            lex_utf8_step *step) {
    if (offset >= text.byte_count) {
        return false;
    }
    const uint8_t lead = text.bytes[offset];
    if (lead < 0x80U) {
        *step = (lex_utf8_step){.codepoint = lead, .byte_length = 1U};
        return true;
    }
    if ((lead & 0xE0U) == 0xC0U && offset + 1U < text.byte_count) {
        const uint32_t codepoint = ((uint32_t)(lead & 0x1FU) << 6U) |
                                   (uint32_t)(text.bytes[offset + 1U] & 0x3FU);
        *step = (lex_utf8_step){.codepoint = codepoint, .byte_length = 2U};
        return true;
    }
    if ((lead & 0xF0U) == 0xE0U && offset + 2U < text.byte_count) {
        const uint32_t codepoint =
            ((uint32_t)(lead & 0x0FU) << 12U) |
            ((uint32_t)(text.bytes[offset + 1U] & 0x3FU) << 6U) |
            (uint32_t)(text.bytes[offset + 2U] & 0x3FU);
        *step = (lex_utf8_step){.codepoint = codepoint, .byte_length = 3U};
        return true;
    }
    if ((lead & 0xF8U) == 0xF0U && offset + 3U < text.byte_count) {
        const uint32_t codepoint =
            ((uint32_t)(lead & 0x07U) << 18U) |
            ((uint32_t)(text.bytes[offset + 1U] & 0x3FU) << 12U) |
            ((uint32_t)(text.bytes[offset + 2U] & 0x3FU) << 6U) |
            (uint32_t)(text.bytes[offset + 3U] & 0x3FU);
        *step = (lex_utf8_step){.codepoint = codepoint, .byte_length = 4U};
        return true;
    }
    return false;
}

static size_t lex_encode_utf8(uint32_t codepoint, uint8_t bytes_out[4]) {
    if (codepoint <= 0x7FU) {
        bytes_out[0] = (uint8_t)codepoint;
        return 1U;
    }
    if (codepoint <= 0x7FFU) {
        bytes_out[0] = (uint8_t)(0xC0U | (codepoint >> 6U));
        bytes_out[1] = (uint8_t)(0x80U | (codepoint & 0x3FU));
        return 2U;
    }
    if (codepoint <= 0xFFFFU) {
        bytes_out[0] = (uint8_t)(0xE0U | (codepoint >> 12U));
        bytes_out[1] = (uint8_t)(0x80U | ((codepoint >> 6U) & 0x3FU));
        bytes_out[2] = (uint8_t)(0x80U | (codepoint & 0x3FU));
        return 3U;
    }
    bytes_out[0] = (uint8_t)(0xF0U | (codepoint >> 18U));
    bytes_out[1] = (uint8_t)(0x80U | ((codepoint >> 12U) & 0x3FU));
    bytes_out[2] = (uint8_t)(0x80U | ((codepoint >> 6U) & 0x3FU));
    bytes_out[3] = (uint8_t)(0x80U | (codepoint & 0x3FU));
    return 4U;
}

/* --------------------------------------------------------- Thompson NFA */

typedef enum lex_nfa_state_kind {
    SXML_LEX_NFA_STATE_EPSILON = 0,
    SXML_LEX_NFA_STATE_SPLIT,
    SXML_LEX_NFA_STATE_BYTE_CLASS,
    SXML_LEX_NFA_STATE_ACCEPT,
} lex_nfa_state_kind;

typedef struct lex_nfa_state {
    lex_nfa_state_kind kind;
    uint32_t target_primary;
    uint32_t target_secondary;
    uint32_t accept_rule_index;
    lex_byte_set byte_set;
} lex_nfa_state;

typedef struct lex_nfa_builder {
    sxml_allocator allocator;
    lex_nfa_state *states;
    size_t state_count;
    size_t state_capacity;
    sxml_lex_error *lex_error;
} lex_nfa_builder;

typedef struct lex_nfa_fragment {
    bool is_present;
    uint32_t start_state;
    uint32_t end_state;
    uint32_t first_state;
    uint32_t last_state;
} lex_nfa_fragment;

static void lex_nfa_builder_release(lex_nfa_builder *builder) {
    sxml_allocator_release(builder->allocator, builder->states);
    builder->states = NULL;
    builder->state_count = 0;
    builder->state_capacity = 0;
}

static sxml_status lex_nfa_add_state(lex_nfa_builder *builder,
                                     const lex_nfa_state *state_value,
                                     uint32_t *state_index_out) {
    if (builder->state_count >= SXML_LEX_MAXIMUM_NFA_STATES) {
        *builder->lex_error = SXML_LEX_ERROR_PATTERN_TOO_COMPLEX;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    if (builder->state_count == builder->state_capacity) {
        const size_t new_capacity =
            builder->state_capacity == 0 ? 64U : builder->state_capacity * 2U;
        void *memory = NULL;
        const sxml_status status = sxml_allocator_allocate(
            builder->allocator,
            (sxml_allocation_request){
                .byte_count = new_capacity * sizeof(lex_nfa_state),
                .alignment = alignof(lex_nfa_state)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        lex_nfa_state *grown = memory;
        if (builder->state_count > 0) {
            memcpy(grown, builder->states,
                   builder->state_count * sizeof(lex_nfa_state));
        }
        sxml_allocator_release(builder->allocator, builder->states);
        builder->states = grown;
        builder->state_capacity = new_capacity;
    }
    const uint32_t assigned = (uint32_t)builder->state_count;
    builder->states[assigned] = *state_value;
    builder->state_count += 1U;
    *state_index_out = assigned;
    return SXML_STATUS_OK;
}

static sxml_status lex_nfa_make_epsilon(lex_nfa_builder *builder,
                                        lex_nfa_fragment *fragment) {
    uint32_t node = 0;
    const sxml_status status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_EPSILON,
                         .target_primary = lex_no_state,
                         .target_secondary = lex_no_state,
                         .accept_rule_index = lex_no_rule},
        &node);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *fragment = (lex_nfa_fragment){
        .is_present = true,
        .start_state = node,
        .end_state = node,
        .first_state = node,
        .last_state = node + 1U,
    };
    return SXML_STATUS_OK;
}

static sxml_status lex_nfa_make_byte_class(lex_nfa_builder *builder,
                                           const lex_byte_set *byte_set,
                                           lex_nfa_fragment *fragment) {
    const uint32_t first_state = (uint32_t)builder->state_count;
    uint32_t end_state = 0;
    sxml_status status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_EPSILON,
                         .target_primary = lex_no_state,
                         .target_secondary = lex_no_state,
                         .accept_rule_index = lex_no_rule},
        &end_state);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint32_t match_state = 0;
    status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_BYTE_CLASS,
                         .target_primary = end_state,
                         .target_secondary = lex_no_state,
                         .accept_rule_index = lex_no_rule,
                         .byte_set = *byte_set},
        &match_state);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *fragment = (lex_nfa_fragment){
        .is_present = true,
        .start_state = match_state,
        .end_state = end_state,
        .first_state = first_state,
        .last_state = (uint32_t)builder->state_count,
    };
    return SXML_STATUS_OK;
}

typedef struct lex_fragment_pair {
    lex_nfa_fragment first;
    lex_nfa_fragment second;
} lex_fragment_pair;

static void lex_nfa_concat(lex_nfa_builder *builder, lex_fragment_pair pair,
                           lex_nfa_fragment *combined) {
    if (!pair.first.is_present) {
        *combined = pair.second;
        return;
    }
    if (!pair.second.is_present) {
        *combined = pair.first;
        return;
    }
    builder->states[pair.first.end_state].target_primary =
        pair.second.start_state;
    *combined = (lex_nfa_fragment){
        .is_present = true,
        .start_state = pair.first.start_state,
        .end_state = pair.second.end_state,
        .first_state = pair.first.first_state < pair.second.first_state
                           ? pair.first.first_state
                           : pair.second.first_state,
        .last_state = pair.first.last_state > pair.second.last_state
                          ? pair.first.last_state
                          : pair.second.last_state,
    };
}

static sxml_status lex_nfa_alternate(lex_nfa_builder *builder,
                                     lex_fragment_pair pair,
                                     lex_nfa_fragment *combined) {
    if (!pair.first.is_present) {
        *combined = pair.second;
        return SXML_STATUS_OK;
    }
    if (!pair.second.is_present) {
        *combined = pair.first;
        return SXML_STATUS_OK;
    }
    uint32_t split_state = 0;
    sxml_status status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_SPLIT,
                         .target_primary = pair.first.start_state,
                         .target_secondary = pair.second.start_state,
                         .accept_rule_index = lex_no_rule},
        &split_state);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint32_t join_state = 0;
    status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_EPSILON,
                         .target_primary = lex_no_state,
                         .target_secondary = lex_no_state,
                         .accept_rule_index = lex_no_rule},
        &join_state);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    builder->states[pair.first.end_state].target_primary = join_state;
    builder->states[pair.second.end_state].target_primary = join_state;
    const uint32_t min_first = pair.first.first_state < pair.second.first_state
                                   ? pair.first.first_state
                                   : pair.second.first_state;
    *combined = (lex_nfa_fragment){
        .is_present = true,
        .start_state = split_state,
        .end_state = join_state,
        .first_state = min_first,
        .last_state = (uint32_t)builder->state_count,
    };
    return SXML_STATUS_OK;
}

static sxml_status lex_nfa_clone_fragment(lex_nfa_builder *builder,
                                          lex_nfa_fragment source,
                                          lex_nfa_fragment *clone_out) {
    const uint32_t count = source.last_state - source.first_state;
    if (builder->state_count + count > SXML_LEX_MAXIMUM_NFA_STATES) {
        *builder->lex_error = SXML_LEX_ERROR_PATTERN_TOO_COMPLEX;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    const uint32_t new_base = (uint32_t)builder->state_count;
    for (uint32_t offset = 0; offset < count; offset += 1U) {
        lex_nfa_state copied = builder->states[source.first_state + offset];
        if (copied.target_primary != lex_no_state &&
            copied.target_primary >= source.first_state &&
            copied.target_primary < source.last_state) {
            copied.target_primary =
                new_base + (copied.target_primary - source.first_state);
        }
        if (copied.target_secondary != lex_no_state &&
            copied.target_secondary >= source.first_state &&
            copied.target_secondary < source.last_state) {
            copied.target_secondary =
                new_base + (copied.target_secondary - source.first_state);
        }
        uint32_t ignored_index = 0;
        const sxml_status status =
            lex_nfa_add_state(builder, &copied, &ignored_index);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    *clone_out = (lex_nfa_fragment){
        .is_present = true,
        .start_state = new_base + (source.start_state - source.first_state),
        .end_state = new_base + (source.end_state - source.first_state),
        .first_state = new_base,
        .last_state = new_base + count,
    };
    return SXML_STATUS_OK;
}

typedef struct lex_quantifier_spec {
    uint32_t minimum_count;
    uint32_t maximum_count;
    bool is_unbounded;
} lex_quantifier_spec;

static sxml_status lex_nfa_apply_optional(lex_nfa_builder *builder,
                                          lex_nfa_fragment atom,
                                          lex_nfa_fragment *result) {
    uint32_t join_state = 0;
    sxml_status status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_EPSILON,
                         .target_primary = lex_no_state,
                         .target_secondary = lex_no_state,
                         .accept_rule_index = lex_no_rule},
        &join_state);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint32_t split_state = 0;
    status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_SPLIT,
                         .target_primary = atom.start_state,
                         .target_secondary = join_state,
                         .accept_rule_index = lex_no_rule},
        &split_state);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    builder->states[atom.end_state].target_primary = join_state;
    *result = (lex_nfa_fragment){
        .is_present = true,
        .start_state = split_state,
        .end_state = join_state,
        .first_state = atom.first_state,
        .last_state = (uint32_t)builder->state_count,
    };
    return SXML_STATUS_OK;
}

static sxml_status lex_nfa_apply_star(lex_nfa_builder *builder,
                                      lex_nfa_fragment atom,
                                      lex_nfa_fragment *result) {
    uint32_t join_state = 0;
    sxml_status status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_EPSILON,
                         .target_primary = lex_no_state,
                         .target_secondary = lex_no_state,
                         .accept_rule_index = lex_no_rule},
        &join_state);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint32_t split_state = 0;
    status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_SPLIT,
                         .target_primary = atom.start_state,
                         .target_secondary = join_state,
                         .accept_rule_index = lex_no_rule},
        &split_state);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    builder->states[atom.end_state].target_primary = split_state;
    *result = (lex_nfa_fragment){
        .is_present = true,
        .start_state = split_state,
        .end_state = join_state,
        .first_state = atom.first_state,
        .last_state = (uint32_t)builder->state_count,
    };
    return SXML_STATUS_OK;
}

static sxml_status lex_nfa_apply_plus(lex_nfa_builder *builder,
                                      lex_nfa_fragment atom,
                                      lex_nfa_fragment *result) {
    uint32_t join_state = 0;
    sxml_status status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_EPSILON,
                         .target_primary = lex_no_state,
                         .target_secondary = lex_no_state,
                         .accept_rule_index = lex_no_rule},
        &join_state);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint32_t split_state = 0;
    status = lex_nfa_add_state(
        builder,
        &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_SPLIT,
                         .target_primary = atom.start_state,
                         .target_secondary = join_state,
                         .accept_rule_index = lex_no_rule},
        &split_state);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    builder->states[atom.end_state].target_primary = split_state;
    *result = (lex_nfa_fragment){
        .is_present = true,
        .start_state = atom.start_state,
        .end_state = join_state,
        .first_state = atom.first_state,
        .last_state = (uint32_t)builder->state_count,
    };
    return SXML_STATUS_OK;
}

static sxml_status lex_nfa_apply_quantifier(lex_nfa_builder *builder,
                                            lex_quantifier_spec quantifier,
                                            lex_nfa_fragment *atom) {
    if (quantifier.is_unbounded) {
        if (quantifier.minimum_count == 0) {
            return lex_nfa_apply_star(builder, *atom, atom);
        }
        if (quantifier.minimum_count == 1U) {
            return lex_nfa_apply_plus(builder, *atom, atom);
        }
    } else {
        if (quantifier.minimum_count == 0 && quantifier.maximum_count == 0) {
            return lex_nfa_make_epsilon(builder, atom);
        }
        if (quantifier.minimum_count == 0 && quantifier.maximum_count == 1U) {
            return lex_nfa_apply_optional(builder, *atom, atom);
        }
        if (quantifier.minimum_count == 1U && quantifier.maximum_count == 1U) {
            return SXML_STATUS_OK;
        }
    }

    const lex_nfa_fragment prototype = *atom;
    lex_nfa_fragment accumulator = {.is_present = false};
    for (uint32_t copy_index = 0; copy_index < quantifier.minimum_count;
         copy_index += 1U) {
        lex_nfa_fragment piece = {.is_present = false};
        const sxml_status status =
            lex_nfa_clone_fragment(builder, prototype, &piece);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        lex_nfa_concat(builder,
                       (lex_fragment_pair){.first = accumulator, .second = piece},
                       &accumulator);
    }
    if (quantifier.is_unbounded) {
        lex_nfa_fragment tail = {.is_present = false};
        sxml_status status = lex_nfa_clone_fragment(builder, prototype, &tail);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        status = lex_nfa_apply_star(builder, tail, &tail);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        lex_nfa_concat(builder,
                       (lex_fragment_pair){.first = accumulator, .second = tail},
                       &accumulator);
    } else {
        for (uint32_t copy_index = quantifier.minimum_count;
             copy_index < quantifier.maximum_count; copy_index += 1U) {
            lex_nfa_fragment piece = {.is_present = false};
            sxml_status status =
                lex_nfa_clone_fragment(builder, prototype, &piece);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            status = lex_nfa_apply_optional(builder, piece, &piece);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            lex_nfa_concat(
                builder,
                (lex_fragment_pair){.first = accumulator, .second = piece},
                &accumulator);
        }
    }
    *atom = accumulator;
    return SXML_STATUS_OK;
}

/* ------------------------------------------- UTF-8 codepoint range NFA */

typedef struct lex_codepoint_range {
    uint32_t low;
    uint32_t high;
} lex_codepoint_range;

static sxml_status lex_emit_utf8_same_length(lex_nfa_builder *builder,
                                             lex_codepoint_range range,
                                             lex_nfa_fragment *accumulator) {
    lex_codepoint_range pending[32];
    size_t pending_count = 1U;
    pending[0] = range;

    while (pending_count > 0) {
        pending_count -= 1U;
        const lex_codepoint_range current = pending[pending_count];
        uint8_t low_bytes[4] = {0};
        uint8_t high_bytes[4] = {0};
        const size_t byte_length = lex_encode_utf8(current.low, low_bytes);
        (void)lex_encode_utf8(current.high, high_bytes);

        size_t first_diff = byte_length;
        for (size_t byte_index = 0; byte_index < byte_length; byte_index += 1) {
            if (low_bytes[byte_index] != high_bytes[byte_index]) {
                first_diff = byte_index;
                break;
            }
        }
        bool is_cartesian = true;
        if (first_diff < byte_length) {
            for (size_t byte_index = first_diff + 1U; byte_index < byte_length;
                 byte_index += 1) {
                if (low_bytes[byte_index] != 0x80U ||
                    high_bytes[byte_index] != 0xBFU) {
                    is_cartesian = false;
                    break;
                }
            }
        }
        if (is_cartesian) {
            lex_nfa_fragment chain = {.is_present = false};
            for (size_t byte_index = 0; byte_index < byte_length;
                 byte_index += 1) {
                lex_byte_set byte_set = {{0}};
                lex_byte_set_add_range(&byte_set, low_bytes[byte_index],
                                       high_bytes[byte_index]);
                lex_nfa_fragment step = {.is_present = false};
                const sxml_status status =
                    lex_nfa_make_byte_class(builder, &byte_set, &step);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
                lex_nfa_concat(
                    builder,
                    (lex_fragment_pair){.first = chain, .second = step},
                    &chain);
            }
            const sxml_status status = lex_nfa_alternate(
                builder,
                (lex_fragment_pair){.first = *accumulator, .second = chain},
                accumulator);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            continue;
        }
        const uint32_t shift_bits =
            (uint32_t)(6U * (byte_length - 1U - first_diff));
        const uint32_t stride = UINT32_C(1) << shift_bits;
        const uint32_t mask = stride - 1U;
        if ((current.low & mask) != 0) {
            const uint32_t split_point = current.low | mask;
            pending[pending_count] = (lex_codepoint_range){
                .low = split_point + 1U, .high = current.high};
            pending_count += 1U;
            pending[pending_count] = (lex_codepoint_range){
                .low = current.low, .high = split_point};
            pending_count += 1U;
        } else {
            const uint32_t split_point = current.high & ~mask;
            pending[pending_count] = (lex_codepoint_range){
                .low = split_point, .high = current.high};
            pending_count += 1U;
            pending[pending_count] = (lex_codepoint_range){
                .low = current.low, .high = split_point - 1U};
            pending_count += 1U;
        }
    }
    return SXML_STATUS_OK;
}

typedef struct lex_range_list {
    lex_codepoint_range ranges[SXML_LEX_MAXIMUM_CLASS_RANGES];
    size_t count;
} lex_range_list;

static sxml_status lex_range_list_add(lex_range_list *list,
                                      lex_codepoint_range range,
                                      sxml_lex_error *lex_error) {
    if (range.low > range.high) {
        return SXML_STATUS_OK;
    }
    if (list->count >= SXML_LEX_MAXIMUM_CLASS_RANGES) {
        *lex_error = SXML_LEX_ERROR_PATTERN_TOO_COMPLEX;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    list->ranges[list->count] = range;
    list->count += 1U;
    return SXML_STATUS_OK;
}

static void lex_range_list_normalize(lex_range_list *list) {
    /* Insertion sort by low then high (count <= 512). */
    for (size_t index = 1U; index < list->count; index += 1U) {
        const lex_codepoint_range value = list->ranges[index];
        size_t cursor = index;
        while (cursor > 0 && (list->ranges[cursor - 1U].low > value.low ||
                              (list->ranges[cursor - 1U].low == value.low &&
                               list->ranges[cursor - 1U].high > value.high))) {
            list->ranges[cursor] = list->ranges[cursor - 1U];
            cursor -= 1U;
        }
        list->ranges[cursor] = value;
    }
    if (list->count == 0) {
        return;
    }
    size_t write_index = 0;
    for (size_t read_index = 1U; read_index < list->count; read_index += 1U) {
        const lex_codepoint_range next = list->ranges[read_index];
        if (next.low <= list->ranges[write_index].high + 1U) {
            if (next.high > list->ranges[write_index].high) {
                list->ranges[write_index].high = next.high;
            }
        } else {
            write_index += 1U;
            list->ranges[write_index] = next;
        }
    }
    list->count = write_index + 1U;
}

static sxml_status lex_emit_codepoint_ranges(lex_nfa_builder *builder,
                                             const lex_range_list *ranges,
                                             lex_nfa_fragment *fragment_out) {
    /* Collect all ASCII bytes into a single BYTE_CLASS state; emit non-ASCII
       UTF-8 subranges via lex_emit_utf8_same_length. */
    static const lex_codepoint_range utf8_bands[4] = {
        {.low = 0x0080U, .high = 0x07FFU},
        {.low = 0x0800U, .high = 0xD7FFU},
        {.low = 0xE000U, .high = 0xFFFFU},
        {.low = 0x10000U, .high = 0x10FFFFU},
    };
    lex_byte_set ascii_set = {{0}};
    lex_nfa_fragment accumulator = {.is_present = false};
    for (size_t range_index = 0; range_index < ranges->count;
         range_index += 1U) {
        const lex_codepoint_range range = ranges->ranges[range_index];
        if (range.low <= 0x7FU) {
            const uint8_t high_ascii =
                range.high <= 0x7FU ? (uint8_t)range.high : (uint8_t)0x7FU;
            lex_byte_set_add_range(&ascii_set, (uint8_t)range.low, high_ascii);
        }
        if (range.high >= 0x80U) {
            for (size_t band_index = 0; band_index < 4U; band_index += 1U) {
                const uint32_t sub_low = range.low > utf8_bands[band_index].low
                                             ? range.low
                                             : utf8_bands[band_index].low;
                const uint32_t sub_high =
                    range.high < utf8_bands[band_index].high
                        ? range.high
                        : utf8_bands[band_index].high;
                if (sub_low <= sub_high) {
                    const sxml_status status = lex_emit_utf8_same_length(
                        builder,
                        (lex_codepoint_range){.low = sub_low, .high = sub_high},
                        &accumulator);
                    if (status != SXML_STATUS_OK) {
                        return status;
                    }
                }
            }
        }
    }
    if (!lex_byte_set_is_empty(&ascii_set)) {
        lex_nfa_fragment ascii_fragment = {.is_present = false};
        sxml_status status =
            lex_nfa_make_byte_class(builder, &ascii_set, &ascii_fragment);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        status = lex_nfa_alternate(
            builder,
            (lex_fragment_pair){.first = ascii_fragment, .second = accumulator},
            &accumulator);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if (!accumulator.is_present) {
        /* Empty character class (matches nothing): emit an empty byte_set. */
        const lex_byte_set empty_set = {{0}};
        return lex_nfa_make_byte_class(builder, &empty_set, fragment_out);
    }
    *fragment_out = accumulator;
    return SXML_STATUS_OK;
}

static sxml_status lex_complement_ranges(const lex_range_list *excluded,
                                         lex_range_list *included,
                                         sxml_lex_error *lex_error) {
    included->count = 0;
    static const lex_codepoint_range valid_bands[2] = {
        {.low = 0x0000U, .high = 0xD7FFU},
        {.low = 0xE000U, .high = 0x10FFFFU},
    };
    for (size_t band_index = 0; band_index < 2U; band_index += 1U) {
        uint32_t cursor = valid_bands[band_index].low;
        const uint32_t band_end = valid_bands[band_index].high;
        for (size_t range_index = 0; range_index < excluded->count;
             range_index += 1U) {
            const lex_codepoint_range skip = excluded->ranges[range_index];
            if (skip.high < cursor) {
                continue;
            }
            if (skip.low > band_end) {
                break;
            }
            if (skip.low > cursor) {
                const sxml_status status = lex_range_list_add(
                    included,
                    (lex_codepoint_range){.low = cursor, .high = skip.low - 1U},
                    lex_error);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
            }
            if (skip.high >= band_end) {
                cursor = band_end + 1U;
                break;
            }
            cursor = skip.high + 1U;
        }
        if (cursor <= band_end) {
            const sxml_status status = lex_range_list_add(
                included, (lex_codepoint_range){.low = cursor, .high = band_end},
                lex_error);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
    }
    return SXML_STATUS_OK;
}

/* --------------------------------------------------- Iterative regex parser */

typedef struct lex_parser {
    sxml_byte_view pattern;
    size_t offset;
    lex_nfa_builder *nfa;
} lex_parser;

typedef struct lex_escape_result {
    bool is_class;
    uint32_t codepoint;
    lex_range_list class_ranges;
} lex_escape_result;

static bool lex_hex_digit(uint8_t byte_value, uint32_t *digit_out) {
    if (byte_value >= '0' && byte_value <= '9') {
        *digit_out = (uint32_t)(byte_value - '0');
        return true;
    }
    if (byte_value >= 'a' && byte_value <= 'f') {
        *digit_out = (uint32_t)(byte_value - 'a' + 10U);
        return true;
    }
    if (byte_value >= 'A' && byte_value <= 'F') {
        *digit_out = (uint32_t)(byte_value - 'A' + 10U);
        return true;
    }
    return false;
}

static sxml_status lex_add_shorthand_ranges(uint8_t code, lex_range_list *list,
                                            sxml_lex_error *lex_error) {
    lex_range_list base = {.count = 0};
    const bool is_negated = (code == 'D' || code == 'S' || code == 'W');
    const uint8_t lower_code = is_negated ? (uint8_t)(code + ('a' - 'A')) : code;
    sxml_status status = SXML_STATUS_OK;
    if (lower_code == 'd') {
        status = lex_range_list_add(
            &base, (lex_codepoint_range){.low = '0', .high = '9'}, lex_error);
    } else if (lower_code == 's') {
        status = lex_range_list_add(
            &base, (lex_codepoint_range){.low = '\t', .high = '\n'}, lex_error);
        if (status == SXML_STATUS_OK) {
            status = lex_range_list_add(
                &base, (lex_codepoint_range){.low = '\r', .high = '\r'},
                lex_error);
        }
        if (status == SXML_STATUS_OK) {
            status = lex_range_list_add(
                &base, (lex_codepoint_range){.low = ' ', .high = ' '},
                lex_error);
        }
    } else {
        status = lex_range_list_add(
            &base, (lex_codepoint_range){.low = '0', .high = '9'}, lex_error);
        if (status == SXML_STATUS_OK) {
            status = lex_range_list_add(
                &base, (lex_codepoint_range){.low = 'A', .high = 'Z'},
                lex_error);
        }
        if (status == SXML_STATUS_OK) {
            status = lex_range_list_add(
                &base, (lex_codepoint_range){.low = '_', .high = '_'},
                lex_error);
        }
        if (status == SXML_STATUS_OK) {
            status = lex_range_list_add(
                &base, (lex_codepoint_range){.low = 'a', .high = 'z'},
                lex_error);
        }
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    lex_range_list_normalize(&base);
    if (is_negated) {
        lex_range_list negated = {.count = 0};
        status = lex_complement_ranges(&base, &negated, lex_error);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        for (size_t index = 0; index < negated.count; index += 1U) {
            status =
                lex_range_list_add(list, negated.ranges[index], lex_error);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        return SXML_STATUS_OK;
    }
    for (size_t index = 0; index < base.count; index += 1U) {
        status = lex_range_list_add(list, base.ranges[index], lex_error);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    return SXML_STATUS_OK;
}

static sxml_status lex_parse_escape(lex_parser *parser,
                                    lex_escape_result *result_out) {
    *result_out = (lex_escape_result){.is_class = false, .codepoint = 0};
    if (parser->offset >= parser->pattern.byte_count) {
        *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    lex_utf8_step step = {0};
    if (!lex_decode_utf8(parser->pattern, parser->offset, &step)) {
        *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    parser->offset += step.byte_length;
    if (step.codepoint >= '1' && step.codepoint <= '9') {
        *parser->nfa->lex_error = SXML_LEX_ERROR_NON_REGULAR_PATTERN;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    if (step.codepoint == 'b' || step.codepoint == 'B' ||
        step.codepoint == 'k' || step.codepoint == 'A' ||
        step.codepoint == 'Z' || step.codepoint == 'z' ||
        step.codepoint == 'G') {
        *parser->nfa->lex_error = SXML_LEX_ERROR_NON_REGULAR_PATTERN;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    if (step.codepoint == 'p' || step.codepoint == 'P') {
        *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    if (step.codepoint == 'n') {
        result_out->codepoint = '\n';
        return SXML_STATUS_OK;
    }
    if (step.codepoint == 'r') {
        result_out->codepoint = '\r';
        return SXML_STATUS_OK;
    }
    if (step.codepoint == 't') {
        result_out->codepoint = '\t';
        return SXML_STATUS_OK;
    }
    if (step.codepoint == 'f') {
        result_out->codepoint = '\f';
        return SXML_STATUS_OK;
    }
    if (step.codepoint == 'v') {
        result_out->codepoint = '\v';
        return SXML_STATUS_OK;
    }
    if (step.codepoint == 'd' || step.codepoint == 'D' ||
        step.codepoint == 's' || step.codepoint == 'S' ||
        step.codepoint == 'w' || step.codepoint == 'W') {
        result_out->is_class = true;
        return lex_add_shorthand_ranges((uint8_t)step.codepoint,
                                        &result_out->class_ranges,
                                        parser->nfa->lex_error);
    }
    if (step.codepoint == 'x' || step.codepoint == 'u') {
        const size_t digit_count = step.codepoint == 'x' ? 2U : 4U;
        if (parser->offset + digit_count > parser->pattern.byte_count) {
            *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
            return SXML_STATUS_DYNAMIC_ERROR;
        }
        uint32_t value = 0;
        for (size_t index = 0; index < digit_count; index += 1U) {
            uint32_t digit = 0;
            if (!lex_hex_digit(parser->pattern.bytes[parser->offset + index],
                               &digit)) {
                *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
                return SXML_STATUS_DYNAMIC_ERROR;
            }
            value = (value << 4U) | digit;
        }
        parser->offset += digit_count;
        if (value >= 0xD800U && value <= 0xDFFFU) {
            *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
            return SXML_STATUS_DYNAMIC_ERROR;
        }
        result_out->codepoint = value;
        return SXML_STATUS_OK;
    }
    result_out->codepoint = step.codepoint;
    return SXML_STATUS_OK;
}

static sxml_status lex_parse_char_class(lex_parser *parser,
                                        lex_nfa_fragment *fragment_out) {
    bool is_negated = false;
    if (parser->offset < parser->pattern.byte_count &&
        parser->pattern.bytes[parser->offset] == '^') {
        is_negated = true;
        parser->offset += 1U;
    }
    lex_range_list raw_ranges = {.count = 0};
    bool is_first_item = true;
    while (parser->offset < parser->pattern.byte_count) {
        const uint8_t current_byte = parser->pattern.bytes[parser->offset];
        if (current_byte == ']' && !is_first_item) {
            parser->offset += 1U;
            lex_range_list_normalize(&raw_ranges);
            if (is_negated) {
                lex_range_list complemented = {.count = 0};
                const sxml_status status = lex_complement_ranges(
                    &raw_ranges, &complemented, parser->nfa->lex_error);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
                return lex_emit_codepoint_ranges(parser->nfa, &complemented,
                                                 fragment_out);
            }
            return lex_emit_codepoint_ranges(parser->nfa, &raw_ranges,
                                             fragment_out);
        }
        is_first_item = false;
        lex_escape_result first_item = {0};
        if (current_byte == '\\') {
            parser->offset += 1U;
            const sxml_status status = lex_parse_escape(parser, &first_item);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        } else {
            lex_utf8_step step = {0};
            if (!lex_decode_utf8(parser->pattern, parser->offset, &step)) {
                *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
                return SXML_STATUS_DYNAMIC_ERROR;
            }
            parser->offset += step.byte_length;
            first_item.codepoint = step.codepoint;
        }
        if (first_item.is_class) {
            for (size_t index = 0; index < first_item.class_ranges.count;
                 index += 1U) {
                const sxml_status status = lex_range_list_add(
                    &raw_ranges, first_item.class_ranges.ranges[index],
                    parser->nfa->lex_error);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
            }
            continue;
        }
        /* Check for range a-z when '-' is not immediately before ']'. */
        if (parser->offset + 1U < parser->pattern.byte_count &&
            parser->pattern.bytes[parser->offset] == '-' &&
            parser->pattern.bytes[parser->offset + 1U] != ']') {
            parser->offset += 1U;
            lex_escape_result second_item = {0};
            if (parser->pattern.bytes[parser->offset] == '\\') {
                parser->offset += 1U;
                const sxml_status status =
                    lex_parse_escape(parser, &second_item);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
                if (second_item.is_class) {
                    *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
                    return SXML_STATUS_DYNAMIC_ERROR;
                }
            } else {
                lex_utf8_step step = {0};
                if (!lex_decode_utf8(parser->pattern, parser->offset, &step)) {
                    *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
                    return SXML_STATUS_DYNAMIC_ERROR;
                }
                parser->offset += step.byte_length;
                second_item.codepoint = step.codepoint;
            }
            if (second_item.codepoint < first_item.codepoint) {
                *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
                return SXML_STATUS_DYNAMIC_ERROR;
            }
            const sxml_status status = lex_range_list_add(
                &raw_ranges,
                (lex_codepoint_range){.low = first_item.codepoint,
                                      .high = second_item.codepoint},
                parser->nfa->lex_error);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        } else {
            const sxml_status status = lex_range_list_add(
                &raw_ranges,
                (lex_codepoint_range){.low = first_item.codepoint,
                                      .high = first_item.codepoint},
                parser->nfa->lex_error);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
    }
    *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
    return SXML_STATUS_DYNAMIC_ERROR;
}

static sxml_status lex_parse_counted_quantifier(lex_parser *parser,
                                                lex_quantifier_spec *spec_out) {
    /* Current byte is '{'. */
    parser->offset += 1U;
    uint32_t minimum_count = 0;
    bool has_minimum = false;
    while (parser->offset < parser->pattern.byte_count &&
           parser->pattern.bytes[parser->offset] >= '0' &&
           parser->pattern.bytes[parser->offset] <= '9') {
        has_minimum = true;
        minimum_count = minimum_count * 10U +
                        (uint32_t)(parser->pattern.bytes[parser->offset] - '0');
        if (minimum_count > SXML_LEX_MAXIMUM_REPEAT_COUNT) {
            *parser->nfa->lex_error = SXML_LEX_ERROR_PATTERN_TOO_COMPLEX;
            return SXML_STATUS_DYNAMIC_ERROR;
        }
        parser->offset += 1U;
    }
    if (!has_minimum || parser->offset >= parser->pattern.byte_count) {
        *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    if (parser->pattern.bytes[parser->offset] == '}') {
        parser->offset += 1U;
        *spec_out = (lex_quantifier_spec){.minimum_count = minimum_count,
                                          .maximum_count = minimum_count,
                                          .is_unbounded = false};
        return SXML_STATUS_OK;
    }
    if (parser->pattern.bytes[parser->offset] != ',') {
        *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    parser->offset += 1U;
    if (parser->offset < parser->pattern.byte_count &&
        parser->pattern.bytes[parser->offset] == '}') {
        parser->offset += 1U;
        *spec_out = (lex_quantifier_spec){.minimum_count = minimum_count,
                                          .maximum_count = 0,
                                          .is_unbounded = true};
        return SXML_STATUS_OK;
    }
    uint32_t maximum_count = 0;
    bool has_maximum = false;
    while (parser->offset < parser->pattern.byte_count &&
           parser->pattern.bytes[parser->offset] >= '0' &&
           parser->pattern.bytes[parser->offset] <= '9') {
        has_maximum = true;
        maximum_count = maximum_count * 10U +
                        (uint32_t)(parser->pattern.bytes[parser->offset] - '0');
        if (maximum_count > SXML_LEX_MAXIMUM_REPEAT_COUNT) {
            *parser->nfa->lex_error = SXML_LEX_ERROR_PATTERN_TOO_COMPLEX;
            return SXML_STATUS_DYNAMIC_ERROR;
        }
        parser->offset += 1U;
    }
    if (!has_maximum || parser->offset >= parser->pattern.byte_count ||
        parser->pattern.bytes[parser->offset] != '}' ||
        maximum_count < minimum_count) {
        *parser->nfa->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    parser->offset += 1U;
    *spec_out = (lex_quantifier_spec){.minimum_count = minimum_count,
                                      .maximum_count = maximum_count,
                                      .is_unbounded = false};
    return SXML_STATUS_OK;
}

typedef struct lex_group_frame {
    lex_nfa_fragment alternation;
    lex_nfa_fragment sequence;
    lex_nfa_fragment atom;
} lex_group_frame;

static sxml_status lex_flush_atom(lex_nfa_builder *builder,
                                  lex_group_frame *frame) {
    if (frame->atom.is_present) {
        lex_nfa_concat(
            builder,
            (lex_fragment_pair){.first = frame->sequence, .second = frame->atom},
            &frame->sequence);
        frame->atom = (lex_nfa_fragment){.is_present = false};
    }
    return SXML_STATUS_OK;
}

static sxml_status lex_flush_branch(lex_nfa_builder *builder,
                                    lex_group_frame *frame) {
    sxml_status status = lex_flush_atom(builder, frame);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!frame->sequence.is_present) {
        status = lex_nfa_make_epsilon(builder, &frame->sequence);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    status = lex_nfa_alternate(
        builder,
        (lex_fragment_pair){.first = frame->alternation,
                            .second = frame->sequence},
        &frame->alternation);
    frame->sequence = (lex_nfa_fragment){.is_present = false};
    return status;
}

static sxml_status lex_compile_pattern_to_nfa(lex_nfa_builder *builder,
                                              sxml_byte_view pattern,
                                              lex_nfa_fragment *fragment_out) {
    if (pattern.byte_count == 0) {
        *builder->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    lex_parser parser = {.pattern = pattern, .offset = 0, .nfa = builder};
    void *stack_memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        builder->allocator,
        (sxml_allocation_request){
            .byte_count = SXML_LEX_MAXIMUM_GROUP_DEPTH * sizeof(lex_group_frame),
            .alignment = alignof(lex_group_frame)},
        &stack_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    lex_group_frame *frames = stack_memory;
    size_t depth = 1U;
    frames[0] = (lex_group_frame){0};

    while (status == SXML_STATUS_OK && parser.offset < pattern.byte_count) {
        lex_group_frame *frame = &frames[depth - 1U];
        const uint8_t current_byte = pattern.bytes[parser.offset];

        if (current_byte == '^' || current_byte == '$') {
            *builder->lex_error = SXML_LEX_ERROR_NON_REGULAR_PATTERN;
            status = SXML_STATUS_DYNAMIC_ERROR;
            break;
        }
        if (current_byte == '(') {
            status = lex_flush_atom(builder, frame);
            if (status != SXML_STATUS_OK) {
                break;
            }
            if (depth >= SXML_LEX_MAXIMUM_GROUP_DEPTH) {
                *builder->lex_error = SXML_LEX_ERROR_PATTERN_TOO_COMPLEX;
                status = SXML_STATUS_DYNAMIC_ERROR;
                break;
            }
            parser.offset += 1U;
            if (parser.offset < pattern.byte_count &&
                pattern.bytes[parser.offset] == '?') {
                if (parser.offset + 1U < pattern.byte_count &&
                    pattern.bytes[parser.offset + 1U] == ':') {
                    parser.offset += 2U;
                } else {
                    /* Lookahead (?= / (?!, lookbehind (?<= / (?<!, or flags */
                    *builder->lex_error = SXML_LEX_ERROR_NON_REGULAR_PATTERN;
                    status = SXML_STATUS_DYNAMIC_ERROR;
                    break;
                }
            }
            frames[depth] = (lex_group_frame){0};
            depth += 1U;
            continue;
        }
        if (current_byte == ')') {
            if (depth <= 1U) {
                *builder->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
                status = SXML_STATUS_DYNAMIC_ERROR;
                break;
            }
            parser.offset += 1U;
            status = lex_flush_branch(builder, frame);
            if (status != SXML_STATUS_OK) {
                break;
            }
            const lex_nfa_fragment group_fragment = frame->alternation;
            depth -= 1U;
            frames[depth - 1U].atom = group_fragment;
            continue;
        }
        if (current_byte == '|') {
            parser.offset += 1U;
            status = lex_flush_branch(builder, frame);
            continue;
        }
        if (current_byte == '*' || current_byte == '+' || current_byte == '?' ||
            current_byte == '{') {
            if (!frame->atom.is_present) {
                *builder->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
                status = SXML_STATUS_DYNAMIC_ERROR;
                break;
            }
            lex_quantifier_spec quantifier = {0};
            if (current_byte == '*') {
                parser.offset += 1U;
                quantifier = (lex_quantifier_spec){
                    .minimum_count = 0, .maximum_count = 0, .is_unbounded = true};
            } else if (current_byte == '+') {
                parser.offset += 1U;
                quantifier = (lex_quantifier_spec){
                    .minimum_count = 1U, .maximum_count = 0, .is_unbounded = true};
            } else if (current_byte == '?') {
                parser.offset += 1U;
                quantifier = (lex_quantifier_spec){
                    .minimum_count = 0, .maximum_count = 1U, .is_unbounded = false};
            } else {
                status = lex_parse_counted_quantifier(&parser, &quantifier);
                if (status != SXML_STATUS_OK) {
                    break;
                }
            }
            /* Reject non-greedy/lazy or possessive modifiers after quantifier. */
            if (parser.offset < pattern.byte_count &&
                (pattern.bytes[parser.offset] == '?' ||
                 pattern.bytes[parser.offset] == '+')) {
                *builder->lex_error = SXML_LEX_ERROR_NON_REGULAR_PATTERN;
                status = SXML_STATUS_DYNAMIC_ERROR;
                break;
            }
            status =
                lex_nfa_apply_quantifier(builder, quantifier, &frame->atom);
            continue;
        }

        /* Otherwise, parse an atom (char class, dot, escape, or literal). */
        status = lex_flush_atom(builder, frame);
        if (status != SXML_STATUS_OK) {
            break;
        }
        if (current_byte == '[') {
            parser.offset += 1U;
            status = lex_parse_char_class(&parser, &frame->atom);
            continue;
        }
        if (current_byte == '.') {
            parser.offset += 1U;
            /* Dot matches any Unicode scalar except '\n' and '\r'. */
            lex_range_list dot_ranges = {.count = 0};
            status = lex_range_list_add(
                &dot_ranges,
                (lex_codepoint_range){.low = 0x00U, .high = 0x09U},
                builder->lex_error);
            if (status == SXML_STATUS_OK) {
                status = lex_range_list_add(
                    &dot_ranges,
                    (lex_codepoint_range){.low = 0x0BU, .high = 0x0CU},
                    builder->lex_error);
            }
            if (status == SXML_STATUS_OK) {
                status = lex_range_list_add(
                    &dot_ranges,
                    (lex_codepoint_range){.low = 0x0EU, .high = 0xD7FFU},
                    builder->lex_error);
            }
            if (status == SXML_STATUS_OK) {
                status = lex_range_list_add(
                    &dot_ranges,
                    (lex_codepoint_range){.low = 0xE000U, .high = 0x10FFFFU},
                    builder->lex_error);
            }
            if (status == SXML_STATUS_OK) {
                status = lex_emit_codepoint_ranges(builder, &dot_ranges,
                                                   &frame->atom);
            }
            continue;
        }
        if (current_byte == '\\') {
            parser.offset += 1U;
            lex_escape_result escaped = {0};
            status = lex_parse_escape(&parser, &escaped);
            if (status != SXML_STATUS_OK) {
                break;
            }
            if (escaped.is_class) {
                lex_range_list_normalize(&escaped.class_ranges);
                status = lex_emit_codepoint_ranges(
                    builder, &escaped.class_ranges, &frame->atom);
            } else {
                lex_range_list single = {.count = 0};
                status = lex_range_list_add(
                    &single,
                    (lex_codepoint_range){.low = escaped.codepoint,
                                          .high = escaped.codepoint},
                    builder->lex_error);
                if (status == SXML_STATUS_OK) {
                    status = lex_emit_codepoint_ranges(builder, &single,
                                                       &frame->atom);
                }
            }
            continue;
        }
        /* Plain UTF-8 literal codepoint. */
        lex_utf8_step step = {0};
        if (!lex_decode_utf8(pattern, parser.offset, &step)) {
            *builder->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
            status = SXML_STATUS_DYNAMIC_ERROR;
            break;
        }
        parser.offset += step.byte_length;
        lex_range_list literal = {.count = 0};
        status = lex_range_list_add(
            &literal,
            (lex_codepoint_range){.low = step.codepoint,
                                  .high = step.codepoint},
            builder->lex_error);
        if (status == SXML_STATUS_OK) {
            status = lex_emit_codepoint_ranges(builder, &literal, &frame->atom);
        }
    }

    if (status == SXML_STATUS_OK && depth != 1U) {
        *builder->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        status = SXML_STATUS_DYNAMIC_ERROR;
    }
    if (status == SXML_STATUS_OK) {
        status = lex_flush_branch(builder, &frames[0]);
    }
    if (status == SXML_STATUS_OK) {
        *fragment_out = frames[0].alternation;
    }
    sxml_allocator_release(builder->allocator, frames);
    return status;
}

/* ------------------------------------------- Equivalence-class partitioner */

typedef struct lex_equivalence_classes {
    uint8_t byte_to_class[256];
    uint8_t representative_byte[256];
    uint32_t class_count;
} lex_equivalence_classes;

static void lex_build_equivalence_classes(const lex_nfa_builder *nfa,
                                          lex_equivalence_classes *classes) {
    memset(classes->byte_to_class, 0, sizeof(classes->byte_to_class));
    classes->class_count = 1U;

    for (size_t state_index = 0; state_index < nfa->state_count;
         state_index += 1U) {
        const lex_nfa_state *state = &nfa->states[state_index];
        if (state->kind != SXML_LEX_NFA_STATE_BYTE_CLASS) {
            continue;
        }
        bool has_in[256] = {false};
        bool has_out[256] = {false};
        uint16_t split_target[256];
        for (uint32_t class_index = 0; class_index < classes->class_count;
             class_index += 1U) {
            split_target[class_index] = UINT16_MAX;
        }
        for (uint32_t byte_value = 0; byte_value < 256U; byte_value += 1U) {
            const uint8_t current_class = classes->byte_to_class[byte_value];
            if (lex_byte_set_contains(&state->byte_set, (uint8_t)byte_value)) {
                has_in[current_class] = true;
            } else {
                has_out[current_class] = true;
            }
        }
        const uint32_t previous_count = classes->class_count;
        for (uint32_t class_index = 0; class_index < previous_count;
             class_index += 1U) {
            if (has_in[class_index] && has_out[class_index]) {
                split_target[class_index] = (uint16_t)classes->class_count;
                classes->class_count += 1U;
            }
        }
        if (classes->class_count == previous_count) {
            continue;
        }
        for (uint32_t byte_value = 0; byte_value < 256U; byte_value += 1U) {
            const uint8_t current_class = classes->byte_to_class[byte_value];
            if (split_target[current_class] != UINT16_MAX &&
                lex_byte_set_contains(&state->byte_set, (uint8_t)byte_value)) {
                classes->byte_to_class[byte_value] =
                    (uint8_t)split_target[current_class];
            }
        }
    }

    bool seen[256] = {false};
    for (uint32_t byte_value = 0; byte_value < 256U; byte_value += 1U) {
        const uint8_t class_id = classes->byte_to_class[byte_value];
        if (!seen[class_id]) {
            seen[class_id] = true;
            classes->representative_byte[class_id] = (uint8_t)byte_value;
        }
    }
}

/* ------------------------------------------- Subset construction (NFA->DFA) */

typedef struct lex_subset_builder {
    sxml_allocator allocator;
    const lex_nfa_builder *nfa;
    const lex_equivalence_classes *classes;
    sxml_lex_error *lex_error;
    size_t word_count;
    /* State bitset storage: state_count * word_count uint64_t words. */
    uint64_t *state_bitsets;
    uint32_t *state_hashes;
    uint32_t *transitions;
    uint32_t *accept_rules;
    size_t state_count;
    size_t state_capacity;
    /* Open-addressing hash table storing (dfa_state_index + 1), 0 = empty. */
    uint32_t *hash_buckets;
    size_t hash_capacity;
    /* Scratch buffers for epsilon closure & move. */
    uint64_t *closure_bits;
    uint64_t *move_bits;
    uint32_t *work_stack;
} lex_subset_builder;

static void lex_subset_builder_release(lex_subset_builder *subset) {
    sxml_allocator_release(subset->allocator, subset->state_bitsets);
    sxml_allocator_release(subset->allocator, subset->state_hashes);
    sxml_allocator_release(subset->allocator, subset->transitions);
    sxml_allocator_release(subset->allocator, subset->accept_rules);
    sxml_allocator_release(subset->allocator, subset->hash_buckets);
    sxml_allocator_release(subset->allocator, subset->closure_bits);
    sxml_allocator_release(subset->allocator, subset->move_bits);
    sxml_allocator_release(subset->allocator, subset->work_stack);
    memset(subset, 0, sizeof(*subset));
}

static uint32_t lex_bitset_hash(const uint64_t *words, size_t word_count) {
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t index = 0; index < word_count; index += 1U) {
        hash ^= words[index];
        hash *= UINT64_C(1099511628211);
    }
    return (uint32_t)(hash ^ (hash >> 32U));
}

static sxml_status lex_subset_rehash(lex_subset_builder *subset,
                                     size_t new_capacity) {
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(
        subset->allocator,
        (sxml_allocation_request){
            .byte_count = new_capacity * sizeof(uint32_t),
            .alignment = alignof(uint32_t)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint32_t *buckets = memory;
    memset(buckets, 0, new_capacity * sizeof(uint32_t));
    const size_t mask = new_capacity - 1U;
    for (size_t state_index = 1U; state_index < subset->state_count;
         state_index += 1U) {
        size_t slot = subset->state_hashes[state_index] & mask;
        while (buckets[slot] != 0) {
            slot = (slot + 1U) & mask;
        }
        buckets[slot] = (uint32_t)(state_index + 1U);
    }
    sxml_allocator_release(subset->allocator, subset->hash_buckets);
    subset->hash_buckets = buckets;
    subset->hash_capacity = new_capacity;
    return SXML_STATUS_OK;
}

static sxml_status lex_subset_grow_states(lex_subset_builder *subset) {
    const size_t new_capacity =
        subset->state_capacity == 0 ? 64U : subset->state_capacity * 2U;
    const size_t class_count = subset->classes->class_count;
    void *new_bitsets = NULL;
    void *new_hashes = NULL;
    void *new_transitions = NULL;
    void *new_accepts = NULL;

    sxml_status status = sxml_allocator_allocate(
        subset->allocator,
        (sxml_allocation_request){
            .byte_count = new_capacity * subset->word_count * sizeof(uint64_t),
            .alignment = alignof(uint64_t)},
        &new_bitsets);
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            subset->allocator,
            (sxml_allocation_request){
                .byte_count = new_capacity * sizeof(uint32_t),
                .alignment = alignof(uint32_t)},
            &new_hashes);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            subset->allocator,
            (sxml_allocation_request){
                .byte_count = new_capacity * class_count * sizeof(uint32_t),
                .alignment = alignof(uint32_t)},
            &new_transitions);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            subset->allocator,
            (sxml_allocation_request){
                .byte_count = new_capacity * sizeof(uint32_t),
                .alignment = alignof(uint32_t)},
            &new_accepts);
    }
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(subset->allocator, new_bitsets);
        sxml_allocator_release(subset->allocator, new_hashes);
        sxml_allocator_release(subset->allocator, new_transitions);
        sxml_allocator_release(subset->allocator, new_accepts);
        return status;
    }
    if (subset->state_count > 0) {
        memcpy(new_bitsets, subset->state_bitsets,
               subset->state_count * subset->word_count * sizeof(uint64_t));
        memcpy(new_hashes, subset->state_hashes,
               subset->state_count * sizeof(uint32_t));
        memcpy(new_transitions, subset->transitions,
               subset->state_count * class_count * sizeof(uint32_t));
        memcpy(new_accepts, subset->accept_rules,
               subset->state_count * sizeof(uint32_t));
    }
    sxml_allocator_release(subset->allocator, subset->state_bitsets);
    sxml_allocator_release(subset->allocator, subset->state_hashes);
    sxml_allocator_release(subset->allocator, subset->transitions);
    sxml_allocator_release(subset->allocator, subset->accept_rules);
    subset->state_bitsets = new_bitsets;
    subset->state_hashes = new_hashes;
    subset->transitions = new_transitions;
    subset->accept_rules = new_accepts;
    subset->state_capacity = new_capacity;
    return SXML_STATUS_OK;
}

static uint32_t lex_subset_close_epsilon(lex_subset_builder *subset,
                                         const uint64_t *seed_bits) {
    const size_t word_count = subset->word_count;
    memcpy(subset->closure_bits, seed_bits, word_count * sizeof(uint64_t));
    size_t stack_top = 0;
    for (size_t word_index = 0; word_index < word_count; word_index += 1U) {
        uint64_t bits = seed_bits[word_index];
        while (bits != 0) {
            const uint32_t bit = (uint32_t)__builtin_ctzll(bits);
            bits &= bits - UINT64_C(1);
            subset->work_stack[stack_top] = (uint32_t)(word_index * 64U + bit);
            stack_top += 1U;
        }
    }

    uint32_t best_rule = lex_no_rule;
    while (stack_top > 0) {
        stack_top -= 1U;
        const uint32_t nfa_index = subset->work_stack[stack_top];
        const lex_nfa_state *state = &subset->nfa->states[nfa_index];
        if (state->kind == SXML_LEX_NFA_STATE_ACCEPT) {
            if (state->accept_rule_index < best_rule) {
                best_rule = state->accept_rule_index;
            }
        } else if (state->kind == SXML_LEX_NFA_STATE_EPSILON ||
                   state->kind == SXML_LEX_NFA_STATE_SPLIT) {
            const uint32_t targets[2] = {state->target_primary,
                                         state->target_secondary};
            for (size_t edge_index = 0; edge_index < 2U; edge_index += 1U) {
                const uint32_t target = targets[edge_index];
                if (target == lex_no_state) {
                    continue;
                }
                const uint64_t mask = UINT64_C(1) << (target & 63U);
                if ((subset->closure_bits[target >> 6U] & mask) == 0) {
                    subset->closure_bits[target >> 6U] |= mask;
                    subset->work_stack[stack_top] = target;
                    stack_top += 1U;
                }
            }
        }
    }
    return best_rule;
}

static sxml_status lex_subset_intern_closure(lex_subset_builder *subset,
                                             uint32_t accept_rule,
                                             uint32_t *dfa_state_out) {
    const uint32_t hash =
        lex_bitset_hash(subset->closure_bits, subset->word_count);
    if (subset->hash_capacity == 0) {
        const sxml_status status = lex_subset_rehash(subset, 128U);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    const size_t mask = subset->hash_capacity - 1U;
    size_t slot = hash & mask;
    while (subset->hash_buckets[slot] != 0) {
        const uint32_t existing = subset->hash_buckets[slot] - 1U;
        if (subset->state_hashes[existing] == hash &&
            memcmp(&subset->state_bitsets[existing * subset->word_count],
                   subset->closure_bits,
                   subset->word_count * sizeof(uint64_t)) == 0) {
            *dfa_state_out = existing;
            return SXML_STATUS_OK;
        }
        slot = (slot + 1U) & mask;
    }

    if (subset->state_count >= SXML_LEX_MAXIMUM_DFA_STATES) {
        *subset->lex_error = SXML_LEX_ERROR_PATTERN_TOO_COMPLEX;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    if (subset->state_count == subset->state_capacity) {
        const sxml_status status = lex_subset_grow_states(subset);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if ((subset->state_count + 1U) * 10U >= subset->hash_capacity * 7U) {
        const sxml_status status =
            lex_subset_rehash(subset, subset->hash_capacity * 2U);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const size_t new_mask = subset->hash_capacity - 1U;
        slot = hash & new_mask;
        while (subset->hash_buckets[slot] != 0) {
            slot = (slot + 1U) & new_mask;
        }
    }

    const uint32_t assigned = (uint32_t)subset->state_count;
    subset->state_count += 1U;
    memcpy(&subset->state_bitsets[(size_t)assigned * subset->word_count],
           subset->closure_bits, subset->word_count * sizeof(uint64_t));
    subset->state_hashes[assigned] = hash;
    subset->accept_rules[assigned] = accept_rule;
    memset(&subset->transitions[(size_t)assigned * subset->classes->class_count],
           0, subset->classes->class_count * sizeof(uint32_t));
    subset->hash_buckets[slot] = assigned + 1U;
    *dfa_state_out = assigned;
    return SXML_STATUS_OK;
}

typedef struct lex_mode_compile_input {
    const sxml_lex_mode_spec *spec;
    sxml_allocator allocator;
    sxml_lex_error *lex_error;
} lex_mode_compile_input;

static sxml_status lex_compile_mode(lex_mode_compile_input input,
                                    sxml_lex_compiled_mode *mode_out) {
    if (input.spec->rule_count == 0) {
        *input.lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        return SXML_STATUS_DYNAMIC_ERROR;
    }

    lex_nfa_builder nfa = {
        .allocator = input.allocator,
        .lex_error = input.lex_error,
    };
    lex_subset_builder subset = {0};
    sxml_status status = SXML_STATUS_OK;

    uint32_t bol_root = lex_no_state;
    uint32_t non_bol_root = lex_no_state;
    bool has_bol_rules = false;

    for (size_t rule_index = 0; rule_index < input.spec->rule_count;
         rule_index += 1U) {
        const sxml_lex_rule_spec *rule = &input.spec->rules[rule_index];
        lex_nfa_fragment fragment = {.is_present = false};
        status = lex_compile_pattern_to_nfa(&nfa, rule->pattern, &fragment);
        if (status != SXML_STATUS_OK) {
            goto cleanup;
        }
        uint32_t accept_state = 0;
        status = lex_nfa_add_state(
            &nfa,
            &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_ACCEPT,
                             .target_primary = lex_no_state,
                             .target_secondary = lex_no_state,
                             .accept_rule_index = (uint32_t)rule_index},
            &accept_state);
        if (status != SXML_STATUS_OK) {
            goto cleanup;
        }
        nfa.states[fragment.end_state].target_primary = accept_state;

        if (bol_root == lex_no_state) {
            bol_root = fragment.start_state;
        } else {
            uint32_t split_state = 0;
            status = lex_nfa_add_state(
                &nfa,
                &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_SPLIT,
                                 .target_primary = bol_root,
                                 .target_secondary = fragment.start_state,
                                 .accept_rule_index = lex_no_rule},
                &split_state);
            if (status != SXML_STATUS_OK) {
                goto cleanup;
            }
            bol_root = split_state;
        }

        if (rule->at_beginning_of_line) {
            has_bol_rules = true;
        } else {
            if (non_bol_root == lex_no_state) {
                non_bol_root = fragment.start_state;
            } else {
                uint32_t split_state = 0;
                status = lex_nfa_add_state(
                    &nfa,
                    &(lex_nfa_state){.kind = SXML_LEX_NFA_STATE_SPLIT,
                                     .target_primary = non_bol_root,
                                     .target_secondary = fragment.start_state,
                                     .accept_rule_index = lex_no_rule},
                    &split_state);
                if (status != SXML_STATUS_OK) {
                    goto cleanup;
                }
                non_bol_root = split_state;
            }
        }
    }

    lex_equivalence_classes classes = {0};
    lex_build_equivalence_classes(&nfa, &classes);

    subset = (lex_subset_builder){
        .allocator = input.allocator,
        .nfa = &nfa,
        .classes = &classes,
        .lex_error = input.lex_error,
        .word_count = (nfa.state_count + 63U) / 64U,
    };

    void *closure_memory = NULL;
    void *move_memory = NULL;
    void *stack_memory = NULL;
    status = sxml_allocator_allocate(
        input.allocator,
        (sxml_allocation_request){
            .byte_count = subset.word_count * sizeof(uint64_t),
            .alignment = alignof(uint64_t)},
        &closure_memory);
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            input.allocator,
            (sxml_allocation_request){
                .byte_count = subset.word_count * sizeof(uint64_t),
                .alignment = alignof(uint64_t)},
            &move_memory);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            input.allocator,
            (sxml_allocation_request){
                .byte_count = nfa.state_count * sizeof(uint32_t),
                .alignment = alignof(uint32_t)},
            &stack_memory);
    }
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(input.allocator, closure_memory);
        sxml_allocator_release(input.allocator, move_memory);
        sxml_allocator_release(input.allocator, stack_memory);
        goto cleanup;
    }
    subset.closure_bits = closure_memory;
    subset.move_bits = move_memory;
    subset.work_stack = stack_memory;

    /* Allocate dead state 0. */
    status = lex_subset_grow_states(&subset);
    if (status != SXML_STATUS_OK) {
        goto cleanup;
    }
    subset.state_count = 1U;
    memset(subset.state_bitsets, 0, subset.word_count * sizeof(uint64_t));
    subset.state_hashes[0] = 0;
    subset.accept_rules[0] = lex_no_rule;
    memset(subset.transitions, 0, classes.class_count * sizeof(uint32_t));

    /* Compute BOL start state. */
    memset(subset.move_bits, 0, subset.word_count * sizeof(uint64_t));
    subset.move_bits[bol_root >> 6U] |= UINT64_C(1) << (bol_root & 63U);
    const uint32_t bol_start_accept =
        lex_subset_close_epsilon(&subset, subset.move_bits);
    if (bol_start_accept != lex_no_rule) {
        /* A rule matches the empty string -> forbidden. */
        *input.lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        status = SXML_STATUS_DYNAMIC_ERROR;
        goto cleanup;
    }
    uint32_t start_state_bol = 0;
    status = lex_subset_intern_closure(&subset, lex_no_rule, &start_state_bol);
    if (status != SXML_STATUS_OK) {
        goto cleanup;
    }

    uint32_t start_state_non_bol = start_state_bol;
    if (has_bol_rules) {
        if (non_bol_root == lex_no_state) {
            start_state_non_bol = 0;
        } else {
            memset(subset.move_bits, 0, subset.word_count * sizeof(uint64_t));
            subset.move_bits[non_bol_root >> 6U] |=
                UINT64_C(1) << (non_bol_root & 63U);
            const uint32_t non_bol_accept =
                lex_subset_close_epsilon(&subset, subset.move_bits);
            if (non_bol_accept != lex_no_rule) {
                *input.lex_error = SXML_LEX_ERROR_INVALID_SPEC;
                status = SXML_STATUS_DYNAMIC_ERROR;
                goto cleanup;
            }
            status = lex_subset_intern_closure(&subset, lex_no_rule,
                                               &start_state_non_bol);
            if (status != SXML_STATUS_OK) {
                goto cleanup;
            }
        }
    }

    /* BFS expansion of all reachable DFA states. */
    for (size_t dfa_index = 1U; dfa_index < subset.state_count;
         dfa_index += 1U) {
        for (uint32_t class_index = 0; class_index < classes.class_count;
             class_index += 1U) {
            const uint8_t sample_byte = classes.representative_byte[class_index];
            memset(subset.move_bits, 0, subset.word_count * sizeof(uint64_t));
            bool has_move = false;
            const uint64_t *source_bits =
                &subset.state_bitsets[dfa_index * subset.word_count];
            for (size_t word_index = 0; word_index < subset.word_count;
                 word_index += 1U) {
                uint64_t bits = source_bits[word_index];
                while (bits != 0) {
                    const uint32_t bit = (uint32_t)__builtin_ctzll(bits);
                    bits &= bits - UINT64_C(1);
                    const uint32_t nfa_index =
                        (uint32_t)(word_index * 64U + bit);
                    const lex_nfa_state *state = &nfa.states[nfa_index];
                    if (state->kind == SXML_LEX_NFA_STATE_BYTE_CLASS &&
                        lex_byte_set_contains(&state->byte_set, sample_byte)) {
                        const uint32_t target = state->target_primary;
                        subset.move_bits[target >> 6U] |=
                            UINT64_C(1) << (target & 63U);
                        has_move = true;
                    }
                }
            }
            if (!has_move) {
                subset.transitions[dfa_index * classes.class_count +
                                   class_index] = 0;
                continue;
            }
            const uint32_t accept_rule =
                lex_subset_close_epsilon(&subset, subset.move_bits);
            uint32_t target_dfa = 0;
            status =
                lex_subset_intern_closure(&subset, accept_rule, &target_dfa);
            if (status != SXML_STATUS_OK) {
                goto cleanup;
            }
            subset.transitions[dfa_index * classes.class_count + class_index] =
                target_dfa;
        }
    }

    /* Copy compact final DFA tables into mode_out. */
    const size_t transition_count = subset.state_count * classes.class_count;
    void *transitions_memory = NULL;
    void *accepts_memory = NULL;
    status = sxml_allocator_allocate(
        input.allocator,
        (sxml_allocation_request){
            .byte_count = transition_count * sizeof(uint32_t),
            .alignment = alignof(uint32_t)},
        &transitions_memory);
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            input.allocator,
            (sxml_allocation_request){
                .byte_count = subset.state_count * sizeof(uint32_t),
                .alignment = alignof(uint32_t)},
            &accepts_memory);
    }
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(input.allocator, transitions_memory);
        sxml_allocator_release(input.allocator, accepts_memory);
        goto cleanup;
    }
    memcpy(transitions_memory, subset.transitions,
           transition_count * sizeof(uint32_t));
    memcpy(accepts_memory, subset.accept_rules,
           subset.state_count * sizeof(uint32_t));

    memcpy(mode_out->byte_to_class, classes.byte_to_class, 256U);
    mode_out->class_count = classes.class_count;
    mode_out->state_count = (uint32_t)subset.state_count;
    mode_out->start_state_bol = start_state_bol;
    mode_out->start_state_non_bol = start_state_non_bol;
    mode_out->has_bol_rules = has_bol_rules;
    mode_out->transitions = transitions_memory;
    mode_out->accept_rules = accepts_memory;

cleanup:
    lex_subset_builder_release(&subset);
    lex_nfa_builder_release(&nfa);
    return status;
}

/* ------------------------------------------- Public internal lexer API */

static sxml_status lex_copy_bytes(sxml_allocator allocator,
                                  sxml_byte_view source, uint8_t **bytes_out) {
    if (source.byte_count == 0) {
        *bytes_out = NULL;
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = source.byte_count,
                                  .alignment = alignof(uint8_t)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memcpy(memory, source.bytes, source.byte_count);
    *bytes_out = memory;
    return SXML_STATUS_OK;
}

static void lex_release_compiled_mode(sxml_allocator allocator,
                                      sxml_lex_compiled_mode *mode) {
    sxml_allocator_release(allocator, mode->name_bytes);
    if (mode->rules != NULL) {
        for (size_t index = 0; index < mode->rule_count; index += 1U) {
            sxml_allocator_release(allocator, mode->rules[index].kind_bytes);
            sxml_allocator_release(allocator, mode->rules[index].emit_bytes);
        }
        sxml_allocator_release(allocator, mode->rules);
    }
    sxml_allocator_release(allocator, mode->transitions);
    sxml_allocator_release(allocator, mode->accept_rules);
    memset(mode, 0, sizeof(*mode));
}

static size_t lex_find_spec_mode_index(const sxml_lex_compile_spec *spec,
                                       sxml_byte_view mode_name) {
    for (size_t index = 0; index < spec->mode_count; index += 1U) {
        if (spec->modes[index].name.byte_count == mode_name.byte_count &&
            (mode_name.byte_count == 0 ||
             memcmp(spec->modes[index].name.bytes, mode_name.bytes,
                    mode_name.byte_count) == 0)) {
            return index;
        }
    }
    return SIZE_MAX;
}

sxml_status sxml_compiled_lexer_create(sxml_allocator allocator,
                                       const sxml_lex_compile_spec *spec,
                                       sxml_lex_compile_result *result_out) {
    *result_out = (sxml_lex_compile_result){
        .lexer = NULL, .lex_error = SXML_LEX_ERROR_NONE};
    if (spec->mode_count == 0) {
        result_out->lex_error = SXML_LEX_ERROR_INVALID_SPEC;
        return SXML_STATUS_DYNAMIC_ERROR;
    }

    /* Validate initial mode and every rule's goto/push target mode names. */
    const size_t initial_mode_index =
        lex_find_spec_mode_index(spec, spec->initial_mode_name);
    if (initial_mode_index == SIZE_MAX) {
        result_out->lex_error = SXML_LEX_ERROR_UNKNOWN_MODE;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    for (size_t mode_index = 0; mode_index < spec->mode_count;
         mode_index += 1U) {
        const sxml_lex_mode_spec *mode_spec = &spec->modes[mode_index];
        for (size_t rule_index = 0; rule_index < mode_spec->rule_count;
             rule_index += 1U) {
            const sxml_lex_rule_spec *rule = &mode_spec->rules[rule_index];
            if ((rule->action == SXML_LEX_MODE_ACTION_GOTO ||
                 rule->action == SXML_LEX_MODE_ACTION_PUSH) &&
                lex_find_spec_mode_index(spec, rule->target_mode_name) ==
                    SIZE_MAX) {
                result_out->lex_error = SXML_LEX_ERROR_UNKNOWN_MODE;
                return SXML_STATUS_DYNAMIC_ERROR;
            }
        }
    }

    void *lexer_memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_compiled_lexer),
                                  .alignment = alignof(sxml_compiled_lexer)},
        &lexer_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_compiled_lexer *lexer = lexer_memory;
    *lexer = (sxml_compiled_lexer){
        .allocator = allocator,
        .reference_count = 1U,
        .initial_mode_index = (uint32_t)initial_mode_index,
        .mode_count = spec->mode_count,
    };

    void *modes_memory = NULL;
    status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){
            .byte_count = spec->mode_count * sizeof(sxml_lex_compiled_mode),
            .alignment = alignof(sxml_lex_compiled_mode)},
        &modes_memory);
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(allocator, lexer);
        return status;
    }
    lexer->modes = modes_memory;
    memset(lexer->modes, 0, spec->mode_count * sizeof(sxml_lex_compiled_mode));

    for (size_t mode_index = 0; mode_index < spec->mode_count;
         mode_index += 1U) {
        const sxml_lex_mode_spec *mode_spec = &spec->modes[mode_index];
        sxml_lex_compiled_mode *compiled = &lexer->modes[mode_index];

        status = lex_copy_bytes(allocator, mode_spec->name,
                                &compiled->name_bytes);
        if (status != SXML_STATUS_OK) {
            goto fail;
        }
        compiled->name_length = mode_spec->name.byte_count;

        void *rules_memory = NULL;
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){
                .byte_count =
                    mode_spec->rule_count * sizeof(sxml_lex_compiled_rule),
                .alignment = alignof(sxml_lex_compiled_rule)},
            &rules_memory);
        if (status != SXML_STATUS_OK) {
            goto fail;
        }
        compiled->rules = rules_memory;
        compiled->rule_count = mode_spec->rule_count;
        memset(compiled->rules, 0,
               mode_spec->rule_count * sizeof(sxml_lex_compiled_rule));

        for (size_t rule_index = 0; rule_index < mode_spec->rule_count;
             rule_index += 1U) {
            const sxml_lex_rule_spec *rule_spec = &mode_spec->rules[rule_index];
            sxml_lex_compiled_rule *rule_out = &compiled->rules[rule_index];
            status = lex_copy_bytes(allocator, rule_spec->kind,
                                    &rule_out->kind_bytes);
            if (status != SXML_STATUS_OK) {
                goto fail;
            }
            rule_out->kind_length = rule_spec->kind.byte_count;
            rule_out->has_emit = rule_spec->has_emit;
            if (rule_spec->has_emit) {
                status = lex_copy_bytes(allocator, rule_spec->emit,
                                        &rule_out->emit_bytes);
                if (status != SXML_STATUS_OK) {
                    goto fail;
                }
                rule_out->emit_length = rule_spec->emit.byte_count;
            }
            rule_out->skip = rule_spec->skip;
            rule_out->action = rule_spec->action;
            if (rule_spec->action == SXML_LEX_MODE_ACTION_GOTO ||
                rule_spec->action == SXML_LEX_MODE_ACTION_PUSH) {
                rule_out->target_mode_index = (uint32_t)lex_find_spec_mode_index(
                    spec, rule_spec->target_mode_name);
            }
        }

        status = lex_compile_mode(
            (lex_mode_compile_input){.spec = mode_spec,
                                     .allocator = allocator,
                                     .lex_error = &result_out->lex_error},
            compiled);
        if (status != SXML_STATUS_OK) {
            goto fail;
        }
    }

    result_out->lexer = lexer;
    return SXML_STATUS_OK;

fail:
    sxml_compiled_lexer_release(lexer);
    return status;
}

void sxml_compiled_lexer_retain(sxml_compiled_lexer *lexer) {
    if (lexer != NULL) {
        lexer->reference_count += 1U;
    }
}

void sxml_compiled_lexer_release(sxml_compiled_lexer *lexer) {
    if (lexer == NULL) {
        return;
    }
    if (lexer->reference_count > 1U) {
        lexer->reference_count -= 1U;
        return;
    }
    const sxml_allocator allocator = lexer->allocator;
    if (lexer->modes != NULL) {
        for (size_t index = 0; index < lexer->mode_count; index += 1U) {
            lex_release_compiled_mode(allocator, &lexer->modes[index]);
        }
        sxml_allocator_release(allocator, lexer->modes);
    }
    sxml_allocator_release(allocator, lexer);
}

bool sxml_compiled_lexer_find_mode(const sxml_compiled_lexer *lexer,
                                   sxml_byte_view mode_name,
                                   uint32_t *mode_index_out) {
    for (size_t index = 0; index < lexer->mode_count; index += 1U) {
        const sxml_lex_compiled_mode *mode = &lexer->modes[index];
        if (mode->name_length == mode_name.byte_count &&
            (mode_name.byte_count == 0 ||
             memcmp(mode->name_bytes, mode_name.bytes, mode_name.byte_count) ==
                 0)) {
            *mode_index_out = (uint32_t)index;
            return true;
        }
    }
    return false;
}

bool sxml_compiled_lexer_match(const sxml_compiled_lexer *lexer,
                               sxml_lex_match_request request,
                               sxml_lex_match_result *result_out) {
    *result_out = (sxml_lex_match_result){0};
    if (request.mode_index >= lexer->mode_count ||
        request.byte_offset >= request.text.byte_count) {
        return false;
    }
    const sxml_lex_compiled_mode *mode = &lexer->modes[request.mode_index];
    uint32_t state = request.is_at_line_start ? mode->start_state_bol
                                              : mode->start_state_non_bol;
    if (state == 0) {
        return false;
    }

    const uint8_t *byte_to_class = mode->byte_to_class;
    const uint32_t *transitions = mode->transitions;
    const uint32_t *accept_rules = mode->accept_rules;
    const uint32_t class_count = mode->class_count;

    uint32_t best_rule = lex_no_rule;
    size_t best_end = request.byte_offset;
    for (size_t cursor = request.byte_offset; cursor < request.text.byte_count;
         cursor += 1U) {
        const uint32_t byte_class = byte_to_class[request.text.bytes[cursor]];
        state = transitions[(size_t)state * class_count + byte_class];
        if (state == 0) {
            break;
        }
        const uint32_t accepted = accept_rules[state];
        if (accepted != lex_no_rule) {
            best_rule = accepted;
            best_end = cursor + 1U;
        }
    }

    if (best_rule == lex_no_rule) {
        return false;
    }
    *result_out = (sxml_lex_match_result){
        .rule_index = best_rule,
        .end_byte_offset = best_end,
    };
    return true;
}

